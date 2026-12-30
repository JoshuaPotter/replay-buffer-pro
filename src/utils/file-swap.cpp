#include "utils/file-swap.hpp"

#include <system_error>

namespace fs = std::filesystem;

namespace ReplayBufferPro
{
  std::string swapFiles(const std::vector<FileSwap> &swaps)
  {
    std::error_code error;

    // A backup that can't be deleted is still loaded: OBS hasn't restarted since the last update
    for (const FileSwap &swap : swaps)
    {
      fs::remove_all(swap.backup, error);
      if (error)
        return "backup in use: " + error.message();
      if (!fs::exists(swap.staged, error))
        return "staged file missing";
    }

    std::string failure;
    size_t done = 0;
    for (; done < swaps.size() && failure.empty(); done++)
    {
      const FileSwap &swap = swaps[done];
      const bool replaces = fs::exists(swap.target, error);
      if (replaces)
      {
        fs::rename(swap.target, swap.backup, error);
        if (error)
        {
          failure = "couldn't move the current version: " + error.message();
          break;
        }
      }
      fs::rename(swap.staged, swap.target, error);
      if (error)
      {
        failure = "couldn't move the new version in: " + error.message();
        if (replaces)
          fs::rename(swap.backup, swap.target, error);
        break;
      }
    }
    if (failure.empty())
      return {};

    while (done > 0)
    {
      const FileSwap &swap = swaps[--done];
      fs::rename(swap.target, swap.staged, error);
      if (fs::exists(swap.backup, error))
        fs::rename(swap.backup, swap.target, error);
    }
    return failure;
  }
} // namespace ReplayBufferPro
