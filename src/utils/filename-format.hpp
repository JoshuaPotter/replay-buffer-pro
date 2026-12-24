#pragma once

#include <cstddef>
#include <ctime>
#include <string>

namespace ReplayBufferPro
{
  /**
   * @brief Values the filename format's tokens stand for
   */
  struct FilenameTokens
  {
    std::string title;      ///< %TITLE or %WINDOW_TITLE, "Unknown" when empty
    std::string executable; ///< %EXECUTABLE, "Unknown" when empty
    std::string scene;      ///< %SCENE, "Unknown" when empty
    std::tm time{};         ///< %CCYY %MM %DD %hh %mm %ss, local time
  };

  /**
   * @brief Expands a filename format into a file name without its extension
   *
   * Characters Windows does not allow become underscores. A name over the limit
   * gets a shorter title, so the date and time survive, and is cut at the end
   * only when that is not enough.
   *
   * @param format Text with tokens
   * @param tokens Values for the tokens
   * @param maxBytes Longest name to return, in UTF-8 bytes; characters are never split
   * @return File name, or an empty string when nothing usable is left
   * @note Pure C++ so it can be tested without OBS or Qt.
   */
  std::string expandFilenameFormat(const std::string &format, const FilenameTokens &tokens, size_t maxBytes);
}
