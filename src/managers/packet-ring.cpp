/**
 * @file packet-ring.cpp
 * @brief Implementation of the replay buffer packet mirror
 */

#include "managers/packet-ring.hpp"
#include "utils/packet-window.hpp"

// STL includes
#include <algorithm>
#include <utility>

namespace ReplayBufferPro
{
  //=============================================================================
  // PACKET GROUPS
  //=============================================================================

  PacketGroup::~PacketGroup()
  {
    for (auto &packet : packets)
    {
      obs_encoder_packet_release(&packet);
    }
  }

  void PacketGroup::add(encoder_packet *packet)
  {
    encoder_packet ref;
    obs_encoder_packet_ref(&ref, packet);
    packets.push_back(ref);
    bytes += static_cast<int64_t>(ref.size);
  }

  size_t ClipPackets::size() const
  {
    size_t count = 0;
    for (const auto &group : groups)
    {
      count += group->packets.size();
    }
    return count;
  }

  std::vector<const encoder_packet *> ClipPackets::list() const
  {
    std::vector<const encoder_packet *> all;
    all.reserve(size());
    for (const auto &group : groups)
    {
      for (const encoder_packet &packet : group->packets)
      {
        all.push_back(&packet);
      }
    }
    return all;
  }

  //=============================================================================
  // CONSTRUCTORS & DESTRUCTOR
  //=============================================================================

  PacketRing::PacketRing(ReadyCallback onReady)
      : onReady(std::move(onReady))
  {
  }

  PacketRing::~PacketRing()
  {
    attach(nullptr);
  }

  //=============================================================================
  // ATTACHMENT
  //=============================================================================

  void PacketRing::attach(obs_output_t *newOutput)
  {
    // Removing takes the same mutex OBS holds while it runs the callbacks, so
    // once this returns no callback for the old output is in progress.
    if (output)
    {
      obs_output_remove_packet_callback(output, &PacketRing::onPacket, this);
    }

    {
      std::lock_guard<std::mutex> lock(mutex);
      clearLocked();
    }

    output = newOutput ? obs_output_get_ref(newOutput) : nullptr;

    if (output)
    {
      refreshLimits();
      obs_output_add_packet_callback(output, &PacketRing::onPacket, this);
    }
  }

  obs_output_t *PacketRing::attachedOutput() const
  {
    return output.Get();
  }

  void PacketRing::refreshLimits()
  {
    if (!output)
    {
      return;
    }

    OBSDataAutoRelease settings = obs_output_get_settings(output);

    std::lock_guard<std::mutex> lock(mutex);
    maxTimeUsec = obs_data_get_int(settings, "max_time_sec") * 1000000LL;
    maxSizeBytes = obs_data_get_int(settings, "max_size_mb") * (1024LL * 1024LL);
  }

  void PacketRing::clear()
  {
    std::lock_guard<std::mutex> lock(mutex);
    clearLocked();
  }

  void PacketRing::dropPacketsLocked()
  {
    groups.clear();

    curSize = 0;
    lastVideoDtsUsec.reset();
    waitingForKeyframe = true;
    filled = false;
  }

  void PacketRing::clearLocked()
  {
    dropPacketsLocked();
    captures.clear();
  }

  bool PacketRing::covers(int durationSeconds) const
  {
    std::lock_guard<std::mutex> lock(mutex);
    return filled || spanSecondsLocked() >= static_cast<double>(durationSeconds);
  }

  double PacketRing::spanSecondsLocked() const
  {
    if (groups.empty())
    {
      return 0.0;
    }
    return static_cast<double>(lastDtsUsec - groups.front().startDtsUsec) / 1e6;
  }

  //=============================================================================
  // CAPTURES
  //=============================================================================

  uint64_t PacketRing::beginCapture(int64_t pressSysUsec)
  {
    std::lock_guard<std::mutex> lock(mutex);

    Capture capture;
    capture.id = nextCaptureId++;
    capture.pressSysUsec = pressSysUsec;
    captures.push_back(capture);
    return capture.id;
  }

  bool PacketRing::isCaptureReady(uint64_t captureId) const
  {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = std::find_if(captures.begin(), captures.end(),
                           [captureId](const Capture &c) { return c.id == captureId; });
    return it != captures.end() && it->ready;
  }

  void PacketRing::cancelCapture(uint64_t captureId)
  {
    std::lock_guard<std::mutex> lock(mutex);
    captures.erase(std::remove_if(captures.begin(), captures.end(),
                                  [captureId](const Capture &c) { return c.id == captureId; }),
                   captures.end());
  }

  CaptureResult PacketRing::takeCapture(uint64_t captureId, int durationSeconds)
  {
    CaptureResult result;
    std::lock_guard<std::mutex> lock(mutex);

    auto it = std::find_if(captures.begin(), captures.end(),
                           [captureId](const Capture &c) { return c.id == captureId; });
    if (it == captures.end())
    {
      result.reason = "capture-not-found";
      return result;
    }

    const Capture capture = *it;
    captures.erase(it);
    result.bufferedSeconds = spanSecondsLocked();

    if (!capture.ready)
    {
      result.reason = "capture-not-ready";
      return result;
    }

    if (capture.expired)
    {
      result.reason = "timeline-restarted";
      return result;
    }

    // Purging pauses while a capture is open, so this only happens if the
    // timeline restarted in between
    if (groups.empty() || capture.endSeq < groups.front().startSeq)
    {
      result.reason = "capture-purged";
      return result;
    }

    // The group holding the end packet: the newest, or one before it when a
    // keyframe has arrived since
    size_t last = groups.size() - 1;
    while (groups[last].startSeq > capture.endSeq)
    {
      last--;
    }

    // Packets can still be added to that group, so the clip gets its own copy
    // of the list, up to the end packet
    const Group &lastGroup = groups[last];
    const size_t lastCount = static_cast<size_t>(capture.endSeq - lastGroup.startSeq) + 1;
    int64_t lastVideoDts = lastGroup.startDtsUsec;
    auto tail = std::make_shared<PacketGroup>();
    tail->packets.reserve(lastCount);
    for (size_t i = 0; i < lastCount; i++)
    {
      encoder_packet &packet = lastGroup.data->packets[i];
      tail->add(&packet);
      if (packet.type == OBS_ENCODER_VIDEO)
      {
        lastVideoDts = packet.dts_usec;
      }
    }

    const size_t first = findStartGroup(last, lastVideoDts, static_cast<int64_t>(durationSeconds) * 1000000LL,
                                        [this](size_t i) { return groups[i].startDtsUsec; });

    result.packets.groups.reserve(last - first + 1);
    for (size_t i = first; i < last; i++)
    {
      result.packets.groups.push_back(groups[i].data);
    }
    result.packets.groups.push_back(std::move(tail));

    result.clipSeconds = static_cast<double>(lastVideoDts - groups[first].startDtsUsec) / 1e6;
    result.success = true;
    return result;
  }

  //=============================================================================
  // PACKET CALLBACK (interleave thread)
  //=============================================================================

  void PacketRing::onPacket(obs_output_t *, encoder_packet *packet, encoder_packet_time *, void *param)
  {
    static_cast<PacketRing *>(param)->push(packet);
  }

  void PacketRing::push(encoder_packet *packet)
  {
    // The replay buffer only writes its first video track
    if (!packet || (packet->type == OBS_ENCODER_VIDEO && packet->track_idx != 0))
    {
      return;
    }

    const bool keyframe = packet->type == OBS_ENCODER_VIDEO && packet->keyframe;
    std::vector<uint64_t> readyIds;

    {
      std::lock_guard<std::mutex> lock(mutex);

      // The output's timeline starts over each time the buffer starts, and
      // within one session video DTS only rises. A video packet that is not
      // after the last one means a restart whose stop event was suppressed, so
      // drop the old session's packets. Captures still waiting expire: their
      // presses came before the stop, so no packet of the new session ends them.
      if (packet->type == OBS_ENCODER_VIDEO)
      {
        if (lastVideoDtsUsec && packet->dts_usec <= *lastVideoDtsUsec)
        {
          dropPacketsLocked();
          for (auto &capture : captures)
          {
            if (!capture.ready)
            {
              capture.ready = true;
              capture.expired = true;
              readyIds.push_back(capture.id);
            }
          }
        }
        lastVideoDtsUsec = packet->dts_usec;
      }

      // Attached mid-GOP: a clip can only start on a keyframe
      if (!waitingForKeyframe || keyframe)
      {
        waitingForKeyframe = false;
        storeLocked(packet, keyframe, &readyIds);
      }
    }

    for (uint64_t id : readyIds)
    {
      onReady(id);
    }
  }

  void PacketRing::storeLocked(encoder_packet *packet, bool keyframe, std::vector<uint64_t> *readyIds)
  {
    if (captures.empty())
    {
      struct Buffer
      {
        PacketRing &ring;
        bool empty() const { return ring.groups.empty(); }
        size_t keyframes() const { return ring.groups.size(); }
        int64_t bytes() const { return ring.curSize; }
        int64_t frontDtsUsec() const { return ring.groups.front().startDtsUsec; }
        void popGroup() { ring.popGroupLocked(); }
      } buffer{*this};

      purgeBuffer(buffer, packet->dts_usec, static_cast<int64_t>(packet->size), maxTimeUsec,
                  maxSizeBytes);

      // One group larger than the whole size limit empties the buffer. Nothing
      // before the next keyframe can start a clip.
      if (groups.empty() && !keyframe)
      {
        waitingForKeyframe = true;
        return;
      }
    }

    if (keyframe)
    {
      Group group;
      group.data = std::make_shared<PacketGroup>();
      // Groups are usually alike, so this saves growing the list packet by packet
      group.data->packets.reserve(groups.empty() ? 0 : groups.back().data->packets.size() + 16);
      group.startDtsUsec = packet->dts_usec;
      group.startSeq = nextSeq;
      groups.push_back(std::move(group));
    }

    groups.back().data->add(packet);
    curSize += static_cast<int64_t>(packet->size);
    lastDtsUsec = packet->dts_usec;

    // Same rule as OBS's save_ts: the save completes on the first packet
    // whose system time reaches the press, and includes it
    const uint64_t seq = nextSeq++;
    for (auto &capture : captures)
    {
      if (!capture.ready && packet->sys_dts_usec >= capture.pressSysUsec)
      {
        capture.ready = true;
        capture.endSeq = seq;
        readyIds->push_back(capture.id);
      }
    }
  }

  void PacketRing::popGroupLocked()
  {
    curSize -= groups.front().data->bytes;
    groups.pop_front();
    filled = true;
  }

} // namespace ReplayBufferPro
