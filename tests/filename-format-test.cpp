// Unit tests for escapeFilenameTokens and expandFilenameFormat. Built only with -DENABLE_TESTS=ON.

#include "utils/filename-format.hpp"

#include <cstdio>
#include <string>

using ReplayBufferPro::escapeFilenameTokens;
using ReplayBufferPro::expandFilenameFormat;
using ReplayBufferPro::FilenameTokens;

namespace
{
  // The default format once OBS has filled in the date and time
  const std::string DATE = " 2026-08-14 21-04-33";
  const std::string DEFAULT_FORMAT = "%TITLE" + DATE;

  int failures = 0;

  FilenameTokens tokens(const std::string &title, const std::string &executable = "game.exe")
  {
    FilenameTokens values;
    values.title = title;
    values.executable = executable;
    return values;
  }

  void check(const char *what, const std::string &actual, const std::string &expected)
  {
    if (actual != expected)
    {
      std::printf("FAIL %s: got '%s', expected '%s'\n", what, actual.c_str(), expected.c_str());
      failures++;
    }
  }

  std::string repeat(const std::string &text, int count)
  {
    std::string result;
    for (int i = 0; i < count; i++)
    {
      result += text;
    }
    return result;
  }
}

int main()
{
  check("default format", expandFilenameFormat(DEFAULT_FORMAT, tokens("Hades II"), 200), "Hades II" + DATE);
  check("executable", expandFilenameFormat("%EXECUTABLE", tokens("Hades II"), 200), "game.exe");
  check("window title is title", expandFilenameFormat("%WINDOW_TITLE|%TITLE", tokens("Hades II"), 200),
        "Hades II_Hades II");
  FilenameTokens inScene = tokens("Hades II");
  inScene.scene = "Gameplay: 1";
  check("scene", expandFilenameFormat("%SCENE %TITLE", inScene, 200), "Gameplay_ 1 Hades II");
  inScene.captureSource = "Game Capture";
  check("capture source", expandFilenameFormat("%CAPTURE_SOURCE", inScene, 200), "Game Capture");
  check("no capture source", expandFilenameFormat("%CAPTURE_SOURCE", tokens("a"), 200), "Unknown");
  check("no scene", expandFilenameFormat("%SCENE", tokens("a"), 200), "Unknown");
  check("tokens in a value stay", expandFilenameFormat("%TITLE %SCENE", tokens("50%SCENE %TITLE"), 200),
        "50%SCENE %TITLE Unknown");
  check("escapes only the plugin's tokens", escapeFilenameTokens("%TITLE-%WINDOW_TITLE %SCENE %CAPTURE_SOURCE %EXECUTABLE %CCYY %S 5%"),
        "%%TITLE-%%WINDOW_TITLE %%SCENE %%CAPTURE_SOURCE %%EXECUTABLE %CCYY %S 5%");
  check("no title", expandFilenameFormat("%TITLE", tokens(""), 200), "Unknown");
  check("no executable", expandFilenameFormat("%EXECUTABLE", tokens("a", ""), 200), "Unknown");
  check("forbidden characters", expandFilenameFormat("%TITLE", tokens("a/b\\c:d?e\nf"), 200), "a_b_c_d_e_f");
  check("trailing dots and spaces", expandFilenameFormat("%TITLE. .", tokens("a"), 200), "a");
  check("nothing usable", expandFilenameFormat(" . ", tokens("a"), 200), "");

  // At the limit, untouched; past it, the title gives way and the date stays
  const std::string exact(30, 'x');
  check("exact fit", expandFilenameFormat(DEFAULT_FORMAT, tokens(exact), 30 + DATE.size()), exact + DATE);
  check("long title keeps the date",
        expandFilenameFormat(DEFAULT_FORMAT, tokens(std::string(500, 'x')), 30 + DATE.size()), exact + DATE);

  // Three bytes per character: 31 bytes of title only have room for 10
  check("characters stay whole",
        expandFilenameFormat(DEFAULT_FORMAT, tokens(repeat("\xE3\x81\x82", 100)), 31 + DATE.size()),
        repeat("\xE3\x81\x82", 10) + DATE);

  // Nothing to take from the title, or not enough of it
  check("long literal text", expandFilenameFormat(std::string(50, 'y'), tokens("a"), 20), std::string(20, 'y'));
  check("cut leaves no trailing space", expandFilenameFormat("abc def", tokens("a"), 4), "abc");
  const std::string twice = expandFilenameFormat("%TITLE-%TITLE", tokens(std::string(100, 'x')), 60);
  if (twice.size() > 60)
  {
    std::printf("FAIL title used twice: %zu bytes, limit 60\n", twice.size());
    failures++;
  }

  if (failures == 0)
  {
    std::printf("filename-format: all tests passed\n");
  }
  return failures == 0 ? 0 : 1;
}
