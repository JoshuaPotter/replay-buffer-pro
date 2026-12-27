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
    constexpr const char *kMediaSourceId = "ffmpeg_source";
    constexpr const char *kVlcSourceId = "vlc_source";

    bool hasId(const obs_source_t *source, const char *id)
    {
      const char *sourceId = obs_source_get_unversioned_id(source);
      return sourceId && strcmp(sourceId, id) == 0;
    }

    bool isMediaSource(const obs_source_t *source)
    {
      return hasId(source, kMediaSourceId) || hasId(source, kVlcSourceId);
    }
  } // namespace

  void ClipLoader::load(const ClipTarget &target, const std::string &path)
  {
    if (target.isEmpty())
    {
      return;
    }

    OBSSourceAutoRelease source = find(target);
    if (!source)
    {
      Logger::warning("Clip not loaded: no media source \"%s\" in this scene collection", target.name.c_str());
      return;
    }

    // obs_source_update() merges, so the source's other settings are kept
    OBSDataAutoRelease settings = obs_data_create();
    if (hasId(source, kVlcSourceId))
    {
      OBSDataAutoRelease item = obs_data_create();
      obs_data_set_string(item, "value", path.c_str());
      OBSDataArrayAutoRelease playlist = obs_data_array_create();
      obs_data_array_push_back(playlist, item);
      obs_data_set_array(settings, "playlist", playlist);
    }
    else
    {
      obs_data_set_bool(settings, "is_local_file", true);
      obs_data_set_string(settings, "local_file", path.c_str());
    }
    obs_source_update(source, settings);
    Logger::info("Loaded clip into \"%s\": %s", obs_source_get_name(source), path.c_str());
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
