/**
 * @file clip-loader.hpp
 * @brief Loads finished clips into a media source the user picked
 */

#pragma once

// OBS includes
#include <obs.hpp>

// STL includes
#include <string>
#include <vector>

// Local includes
#include "managers/plugin-properties.hpp"

namespace ReplayBufferPro
{
  /**
   * @brief Points a media source at a clip, the way OBS's instant-replay.lua does
   *
   * Works with Media Source and VLC Video Source. Only the source's file
   * changes; playback, looping and scenes stay as the user set them. A source
   * that is live switches to the clip at once. Qt main thread only.
   */
  class ClipLoader
  {
  public:
    /**
     * @brief Loads a clip into the target; does nothing if the target is empty
     * @param path The finished clip
     */
    static void load(const ClipTarget &target, const std::string &path);

    /**
     * @brief The sources in the current scene collection that can play a clip, sorted by name
     */
    static std::vector<ClipTarget> mediaSources();

    /**
     * @brief Finds a target in the current scene collection
     *
     * By UUID, so a renamed source is still found, then by name, so another
     * scene collection's source of the same name works too.
     *
     * @return The media source, or null if there is none
     */
    static OBSSourceAutoRelease find(const ClipTarget &target);
  };
} // namespace ReplayBufferPro
