/**
 * @file filename-format.cpp
 * @brief Expands the custom clip filename format
 */

#include "utils/filename-format.hpp"

#include <utility>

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

    /**
     * @brief The plugin's token at a position in the text
     * @return Its length, or 0 when there is none
     */
    size_t tokenAt(const std::string &text, size_t at, std::string FilenameTokens::**value)
    {
      static const std::pair<std::string, std::string FilenameTokens::*> TOKENS[] = {
          {"%TITLE", &FilenameTokens::title},
          {"%WINDOW_TITLE", &FilenameTokens::title},
          {"%EXECUTABLE", &FilenameTokens::executable},
          {"%CAPTURE_SOURCE", &FilenameTokens::captureSource},
          {"%SCENE", &FilenameTokens::scene},
      };
      for (const auto &[key, member] : TOKENS)
      {
        if (text.compare(at, key.size(), key) == 0)
        {
          *value = member;
          return key.size();
        }
      }
      return 0;
    }

    std::string expand(const std::string &format, const FilenameTokens &tokens)
    {
      std::string name;
      for (size_t at = 0; at < format.size();)
      {
        std::string FilenameTokens::*value = nullptr;
        const size_t length = tokenAt(format, at, &value);
        if (length == 0)
        {
          name += format[at++];
          continue;
        }
        name += (tokens.*value).empty() ? "Unknown" : tokens.*value;
        at += length;
      }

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

  std::string escapeFilenameTokens(const std::string &format)
  {
    std::string escaped;
    for (size_t at = 0; at < format.size(); at++)
    {
      std::string FilenameTokens::*value = nullptr;
      if (tokenAt(format, at, &value) > 0)
      {
        escaped += '%';
      }
      escaped += format[at];
    }
    return escaped;
  }

  std::string expandFilenameFormat(const std::string &format, const FilenameTokens &tokens, size_t maxBytes)
  {
    std::string name = expand(format, tokens);
    if (name.size() > maxBytes)
    {
      const size_t excess = name.size() - maxBytes;
      if (tokens.title.size() > excess)
      {
        FilenameTokens shorter = tokens;
        shorter.title = truncateUtf8(tokens.title, tokens.title.size() - excess);
        name = expand(format, shorter);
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
