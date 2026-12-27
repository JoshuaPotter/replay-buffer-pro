/**
 * @file clip-loader.cpp
 * @brief Loads finished clips into a media source the user picked
 */

#include "managers/clip-loader.hpp"
#include "utils/logger.hpp"

// STL includes
#include <algorithm>
#include <cstring>

namespace ReplayBufferPro
{
  namespace
  {
    bool isMediaSource(const obs_source_t *source)
    {
      const char *id = obs_source_get_unversioned_id(source);
      return id && strcmp(id, "ffmpeg_source") == 0;
    }
  } // namespace

  void ClipLoader::setTarget(const ClipTarget &value)
  {
    if (value.uuid != target.uuid || value.name != target.name)
    {
      clearPending();
    }
    target = value;
  }

  void ClipLoader::setLoadWhileLive(bool enabled)
  {
    loadWhileLive = enabled;
  }

  void ClipLoader::load(const std::string &path)
  {
    if (target.isEmpty())
    {
      return;
    }

    pendingPath = path;
    // Connected before the source is checked, so it cannot go off air unseen
    // in between. The global handler outlives every source, unlike the
    // source's own, which a scene collection switch would destroy.
    deactivatedSignal.Connect(obs_get_signal_handler(), "source_deactivate", onSourceDeactivated, this);
    loadPending(loadWhileLive);

    if (!pendingPath.empty())
    {
      Logger::info("Clip waits until \"%s\" is off air: %s", target.name.c_str(), path.c_str());
    }
  }

  void ClipLoader::loadPending(bool evenIfLive)
  {
    if (pendingPath.empty())
    {
      return;
    }

    OBSSourceAutoRelease source = find(target);
    if (!source)
    {
      Logger::warning("Clip not loaded: no media source \"%s\" in this scene collection", target.name.c_str());
      clearPending();
      return;
    }

    if (!evenIfLive && obs_source_active(source))
    {
      return;
    }

    // obs_source_update() merges, so the source's other settings are kept
    OBSDataAutoRelease settings = obs_data_create();
    obs_data_set_bool(settings, "is_local_file", true);
    obs_data_set_string(settings, "local_file", pendingPath.c_str());
    obs_source_update(source, settings);
    Logger::info("Loaded clip into \"%s\": %s", obs_source_get_name(source), pendingPath.c_str());
    clearPending();
  }

  void ClipLoader::clearPending()
  {
    pendingPath.clear();
    deactivatedSignal.Disconnect();
  }

  void ClipLoader::onSourceDeactivated(void *data, calldata_t *)
  {
    auto *loader = static_cast<ClipLoader *>(data);
    QMetaObject::invokeMethod(loader, [loader]() { loader->loadPending(); }, Qt::QueuedConnection);
  }

  std::vector<ClipTarget> ClipLoader::mediaSources()
  {
    std::vector<ClipTarget> sources;
    obs_enum_sources(
      [](void *data, obs_source_t *source) {
        if (isMediaSource(source))
        {
          static_cast<std::vector<ClipTarget> *>(data)->push_back(
            {obs_source_get_uuid(source), obs_source_get_name(source)});
        }
        return true;
      },
      &sources);
    std::sort(sources.begin(), sources.end(),
              [](const ClipTarget &a, const ClipTarget &b) { return a.name < b.name; });
    return sources;
  }

  OBSSourceAutoRelease ClipLoader::find(const ClipTarget &target)
  {
    OBSSourceAutoRelease source = obs_get_source_by_uuid(target.uuid.c_str());
    if (!source || !isMediaSource(source))
    {
      source = obs_get_source_by_name(target.name.c_str());
    }
    if (source && !isMediaSource(source))
    {
      source = nullptr;
    }
    return source;
  }
} // namespace ReplayBufferPro
