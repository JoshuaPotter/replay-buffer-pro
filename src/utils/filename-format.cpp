/**
 * @file filename-format.cpp
 * @brief Expands the custom clip filename format
 */

#include "utils/filename-format.hpp"

namespace ReplayBufferPro
{
  namespace
  {
    /**
     * @brief Cuts text to at most maxBytes without splitting a UTF-8 character
     */
    std::string truncateUtf8(const std::string &text, size_t maxBytes)
    {
      if (text.size() <= maxBytes)
      {
        return text;
      }

      size_t end = maxBytes;
      while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
      {
        end--;
      }
      return text.substr(0, end);
    }

    std::string expand(const std::string &format, const std::string &title, const FilenameTokens &tokens)
    {
      char date[64]{};
      std::strftime(date, sizeof(date), "%Y-%m-%d %H-%M-%S", &tokens.time);
      const std::string now = date;

      std::string name = format;
      auto replace = [&name](const std::string &key, const std::string &value) {
        size_t at = 0;
        while ((at = name.find(key, at)) != std::string::npos)
        {
          name.replace(at, key.size(), value);
          at += value.size();
        }
      };
      for (const char *key : {"%TITLE", "%WINDOW_TITLE"})
      {
        replace(key, title.empty() ? "Unknown" : title);
      }
      replace("%EXECUTABLE", tokens.executable.empty() ? "Unknown" : tokens.executable);
      replace("%SCENE", tokens.scene.empty() ? "Unknown" : tokens.scene);
      replace("%CCYY", now.substr(0, 4));
      replace("%MM", now.substr(5, 2));
      replace("%DD", now.substr(8, 2));
      replace("%hh", now.substr(11, 2));
      replace("%mm", now.substr(14, 2));
      replace("%ss", now.substr(17, 2));

      for (char &c : name)
      {
        if (std::string("<>:\"/\\|?*").find(c) != std::string::npos || static_cast<unsigned char>(c) < 32)
        {
          c = '_';
        }
      }
      return name;
    }
  } // namespace

  std::string expandFilenameFormat(const std::string &format, const FilenameTokens &tokens, size_t maxBytes)
  {
    std::string name = expand(format, tokens.title, tokens);
    if (name.size() > maxBytes)
    {
      const size_t excess = name.size() - maxBytes;
      if (tokens.title.size() > excess)
      {
        name = expand(format, truncateUtf8(tokens.title, tokens.title.size() - excess), tokens);
      }
      name = truncateUtf8(name, maxBytes);
    }

    // Windows drops trailing dots and spaces
    while (!name.empty() && (name.back() == '.' || name.back() == ' '))
    {
      name.pop_back();
    }
    return name;
  }
}
