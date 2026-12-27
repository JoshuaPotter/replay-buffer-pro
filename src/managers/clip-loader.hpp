/**
 * @file clip-loader.hpp
 * @brief Loads finished clips into a media source the user picked
 */

#pragma once

// OBS includes
#include <obs.hpp>

// Qt includes
#include <QObject>

// STL includes
#include <string>
#include <vector>

// Local includes
#include "managers/plugin-properties.hpp"

namespace ReplayBufferPro
{
  /**
   * @brief Points a media source at each finished clip
   *
   * Only the source's file changes; playback, looping and scenes stay as the
   * user set them. While the source is live (visible in the program output) a
   * clip waits, so a replay on air is never cut off, and the newest one loads
   * once the source is off air.
   *
   * Everything runs on the Qt main thread except onSourceDeactivated().
   */
  class ClipLoader : public QObject
  {
  public:
    using QObject::QObject;

    /**
     * @brief Sets the source clips load into; an empty target turns loading off
     *
     * A clip still waiting for a different source is dropped.
     */
    void setTarget(const ClipTarget &value);

    /**
     * @brief Loads a clip now, or once the source is off air
     * @param path The finished clip
     */
    void load(const std::string &path);

    /**
     * @brief The media sources in the current scene collection, sorted by name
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

  private:
    void loadPending();
    void clearPending();

    /**
     * @brief Global "source_deactivate" handler; posts loadPending() to the main thread
     */
    static void onSourceDeactivated(void *data, calldata_t *);

    ClipTarget target;
    std::string pendingPath;   ///< Clip waiting to load, empty when none is
    OBSSignal deactivatedSignal; ///< Connected only while a clip is waiting
  };
} // namespace ReplayBufferPro
