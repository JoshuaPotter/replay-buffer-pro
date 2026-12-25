#pragma once

#include <cstddef>
#include <string>

namespace ReplayBufferPro
{
  /**
   * @brief Values for the plugin's own tokens in a filename format
   */
  struct FilenameTokens
  {
    std::string title;      ///< %TITLE or %WINDOW_TITLE, "Unknown" when empty
    std::string executable; ///< %EXECUTABLE, "Unknown" when empty
    std::string captureSource; ///< %CAPTURE_SOURCE, "Unknown" when empty
    std::string scene;      ///< %SCENE, "Unknown" when empty
  };

  /**
   * @brief Escapes the plugin's tokens so OBS's own formatter leaves them alone
   *
   * OBS would read %SCENE as its %S and drop the percent sign of the others.
   *
   * @param format Text with the plugin's tokens and OBS's patterns
   * @return Format for os_generate_formatted_filename(), which turns the escapes back into tokens
   */
  std::string escapeFilenameTokens(const std::string &format);

  /**
   * @brief Expands the plugin's tokens into a file name without its extension
   *
   * Runs after OBS has filled in its patterns, and never looks for tokens in a
   * value, so a percent sign in a title stays as it is. Characters Windows does not allow become underscores. A name over the limit
   * gets a shorter title, so the date and time survive. A title no longer than
   * the excess is left whole, and the name is cut at the end instead.
   *
   * @param format Text with the plugin's tokens
   * @param tokens Values for the tokens
   * @param maxBytes Longest name to return, in UTF-8 bytes; characters are never split
   * @return File name, or an empty string when nothing usable is left
   * @note Pure C++ so it can be tested without OBS or Qt.
   */
  std::string expandFilenameFormat(const std::string &format, const FilenameTokens &tokens, size_t maxBytes);
}
