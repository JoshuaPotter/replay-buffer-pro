#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ReplayBufferPro
{
  /**
   * @brief One release's section of the changelog
   */
  struct ChangelogEntry
  {
    std::string version; ///< "1.13.0"
    std::string date;    ///< "2026-12-26"
    std::string body;    ///< Markdown below the heading, trimmed
  };

  /**
   * @brief Reads the releases newer than a version, newest first
   * @param markdown site/src/content/changelog.md: a "## 1.13.0 (2026-12-26)" heading per release
   * @param after The installed version
   * @param upTo The version on offer, so an entry for a later one is left out
   * @note Other headings are skipped. Pure C++ so it can be tested without OBS or Qt.
   */
  std::vector<ChangelogEntry> changelogBetween(std::string_view markdown, std::string_view after,
                                               std::string_view upTo);
} // namespace ReplayBufferPro
