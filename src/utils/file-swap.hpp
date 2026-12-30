#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace ReplayBufferPro
{
  /**
   * @brief One file or folder to put in place of another
   */
  struct FileSwap
  {
    std::filesystem::path staged; ///< The new version, on the same volume as target
    std::filesystem::path target; ///< Where it goes; may not exist yet
    std::filesystem::path backup; ///< Where the current version is moved, on the same volume
  };

  /**
   * @brief Moves every staged item into place, or leaves everything as it was
   *
   * Only renames, because Windows and macOS let a loaded library be renamed
   * but Windows doesn't let it be overwritten or deleted. The backups stay
   * behind for the caller to delete once nothing uses them.
   *
   * @return Empty when every item is in place, else why it failed, after the
   *         items already moved were put back
   * @note Pure C++ so it can be tested without OBS or Qt.
   */
  std::string swapFiles(const std::vector<FileSwap> &swaps);
} // namespace ReplayBufferPro
