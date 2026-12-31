// Unit tests for changelogBetween. Built only with -DENABLE_TESTS=ON.

#include "utils/changelog.hpp"

#include <cstdio>
#include <string>

using ReplayBufferPro::changelogBetween;

namespace
{
  int failures = 0;

  void expect(bool ok, const char *what)
  {
    if (ok)
      return;
    ++failures;
    std::printf("FAIL %s\n", what);
  }

  const std::string CHANGELOG = "# Changelog\n\nIntro.\n\n"
                                "## 1.14.0 (2027-01-05)\n\nLater.\n\n"
                                "## 1.13.0 (2026-12-26)\n\nSummary.\n\n- **One.** Text.\n- **Two.** Text.\n\n"
                                "## Notes\n\nNot a release.\n\n"
                                "## 1.12.0 (2026-12-24)\n\nOlder.\n\n"
                                "## 1.9.0\n\nNo date.\n";
} // namespace

int main()
{
  auto entries = changelogBetween(CHANGELOG, "1.12.0", "1.13.0");
  expect(entries.size() == 1, "only the offered release");
  expect(entries[0].version == "1.13.0" && entries[0].date == "2026-12-26", "version and date");
  expect(entries[0].body == "Summary.\n\n- **One.** Text.\n- **Two.** Text.", "body without heading or blank ends");

  entries = changelogBetween(CHANGELOG, "1.8.0", "1.13.0");
  expect(entries.size() == 3 && entries[1].version == "1.12.0", "every release since, newest first");
  expect(entries[2].version == "1.9.0" && entries[2].date.empty() && entries[2].body == "No date.", "no date");

  expect(changelogBetween(CHANGELOG, "1.13.0", "1.13.0").empty(), "up to date");
  expect(changelogBetween("", "1.0.0", "2.0.0").empty(), "empty text");
  expect(changelogBetween("<html>", "1.0.0", "2.0.0").empty(), "not a changelog");
  expect(changelogBetween("## 1.1.0", "1.0.0", "2.0.0").size() == 1, "heading alone at the start");

  std::string windows;
  for (char c : CHANGELOG)
    windows += c == '\n' ? std::string("\r\n") : std::string(1, c);
  entries = changelogBetween(windows, "1.12.0", "1.13.0");
  expect(entries.size() == 1 && entries[0].date == "2026-12-26", "CRLF line endings");

  std::printf("%d failures\n", failures);
  return failures == 0 ? 0 : 1;
}
