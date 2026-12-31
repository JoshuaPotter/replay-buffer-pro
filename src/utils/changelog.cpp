#include "utils/changelog.hpp"
#include "utils/version-compare.hpp"

namespace ReplayBufferPro
{
  namespace
  {
    std::string_view trim(std::string_view text)
    {
      constexpr std::string_view kSpace = " \t\r\n";
      const size_t first = text.find_first_not_of(kSpace);
      if (first == std::string_view::npos)
        return {};
      return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
    }
  } // namespace

  std::vector<ChangelogEntry> changelogBetween(std::string_view markdown, std::string_view after,
                                               std::string_view upTo)
  {
    constexpr std::string_view kHeading = "## ";
    std::vector<ChangelogEntry> entries;
    size_t position = markdown.substr(0, kHeading.size()) == kHeading ? 0 : markdown.find("\n## ");
    while (position != std::string_view::npos)
    {
      const size_t next = markdown.find("\n## ", position + 1);
      const std::string_view section = trim(markdown.substr(position, next == std::string_view::npos ? next : next - position));
      position = next;

      const size_t lineEnd = section.find('\n');
      const std::string_view heading = trim(section.substr(0, lineEnd)).substr(kHeading.size());
      const size_t open = heading.find(" (");
      const std::string_view version = trim(heading.substr(0, open));
      const auto newer = compareVersions(version, after);
      const auto offered = compareVersions(version, upTo);
      if (!newer || !offered || *newer <= 0 || *offered > 0)
        continue;

      ChangelogEntry entry;
      entry.version = version;
      if (open != std::string_view::npos)
      {
        const std::string_view rest = heading.substr(open + 2);
        entry.date = rest.substr(0, rest.find(')'));
      }
      if (lineEnd != std::string_view::npos)
        entry.body = trim(section.substr(lineEnd));
      entries.push_back(entry);
    }
    return entries;
  }
} // namespace ReplayBufferPro
