/**
 * @file packet-window.hpp
 * @brief Chooses which buffered packets make up a clip, and which to purge
 * @author Joshua Potter
 * @copyright GPL v2 or later
 *
 * Pure logic with no OBS dependency, so it can be unit tested. The packet ring
 * calls it with an accessor over its own storage.
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace ReplayBufferPro
{
  /**
   * @brief Finds the group of pictures a clip starts on
   *
   * That is the newest one starting at or before the clip's last video packet
   * minus the duration, so a clip is never shorter than asked when the buffer
   * holds enough. When the buffer holds less, it is the oldest one.
   *
   * @param last Index of the group that holds the clip's last video packet
   * @param lastVideoDtsUsec Decode time of that packet, in microseconds
   * @param durationUsec Requested clip length in microseconds
   * @param startDtsUsec Accessor returning the decode time of group i's keyframe, for i <= last
   * @return Index of the group to start on
   */
  template <typename StartDts>
  size_t findStartGroup(size_t last, int64_t lastVideoDtsUsec, int64_t durationUsec, StartDts startDtsUsec)
  {
    const int64_t target = lastVideoDtsUsec - durationUsec;
    size_t group = last;
    while (group > 0 && startDtsUsec(group) > target)
    {
      group--;
    }
    return group;
  }

  /**
   * @brief Drops packets from the front of a buffer the way OBS's replay buffer does
   *
   * A port of replay_buffer_purge() in obs-ffmpeg-mux.c, run before each
   * packet is stored, so a mirror holds exactly what OBS holds: whole GOPs are
   * dropped while storing the incoming packet would exceed the size limit or
   * span more than the time limit, but never while the buffer holds two
   * keyframes or fewer.
   *
   * Buffer always starts on a video keyframe and provides empty(), keyframes(),
   * bytes(), frontDtsUsec() and popGroup(), which removes the front keyframe
   * and every packet before the next one.
   *
   * @param incomingDtsUsec dts_usec of the packet about to be stored
   * @param incomingBytes Its size
   * @param maxTimeUsec max_time_sec in microseconds, 0 for none
   * @param maxBytes max_size_mb in bytes, 0 for none
   */
  template <typename Buffer>
  void purgeBuffer(Buffer &buffer, int64_t incomingDtsUsec, int64_t incomingBytes,
                   int64_t maxTimeUsec, int64_t maxBytes)
  {
    if (maxBytes > 0)
    {
      if (buffer.empty() || buffer.keyframes() <= 2)
      {
        return;
      }

      while (!buffer.empty() && buffer.bytes() + incomingBytes > maxBytes)
      {
        buffer.popGroup();
      }
    }

    if (buffer.empty() || buffer.keyframes() <= 2 || maxTimeUsec <= 0)
    {
      return;
    }

    while (!buffer.empty() && incomingDtsUsec - buffer.frontDtsUsec() > maxTimeUsec)
    {
      buffer.popGroup();
    }
  }

} // namespace ReplayBufferPro
