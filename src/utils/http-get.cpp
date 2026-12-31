/**
 * @file http-get.cpp
 * @brief Implementation of the blocking HTTPS download
 */

#include "utils/http-get.hpp"

// Other includes
#include <curl/curl.h>

// STL includes
#include <string>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr long kConnectTimeoutSeconds = 10;

    struct Transfer
    {
      QByteArray body;
      size_t maxBytes;
      const std::atomic<bool> &cancelled;
      const std::function<void(qint64)> &progress;
    };

    size_t appendBody(char *data, size_t size, size_t count, void *userdata)
    {
      auto *transfer = static_cast<Transfer *>(userdata);
      size_t bytes = size * count;
      if (static_cast<size_t>(transfer->body.size()) + bytes > transfer->maxBytes)
      {
        return 0; // Aborts the transfer
      }
      transfer->body.append(data, static_cast<qsizetype>(bytes));
      if (transfer->progress)
      {
        transfer->progress(transfer->body.size());
      }
      return bytes;
    }

    // Returning non-zero aborts the transfer
    int abortIfCancelled(void *clientp, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
    {
      return static_cast<Transfer *>(clientp)->cancelled.load() ? 1 : 0;
    }
  } // namespace

  HttpResult httpGet(const QString &url, size_t maxBytes, long timeoutSeconds, const std::atomic<bool> &cancelled,
                     const std::function<void(qint64)> &progress)
  {
    CURL *curl = curl_easy_init();
    if (!curl)
    {
      return {{}, "curl-init"};
    }

    Transfer transfer{{}, maxBytes, cancelled, progress};
    char errorBuffer[CURL_ERROR_SIZE] = {};
    std::string address = url.toStdString();
    std::string userAgent = std::string("replay-buffer-pro/") + PLUGIN_VERSION;

    curl_easy_setopt(curl, CURLOPT_URL, address.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, kConnectTimeoutSeconds);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSeconds);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendBody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, abortIfCancelled);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &transfer);

    // Trial only: GitHub's machines share an address, which runs out of anonymous API requests
    curl_slist *headers = nullptr;
    const QByteArray token = qgetenv("RBP_TRIAL_TOKEN");
    if (!token.isEmpty() && url.startsWith("https://api.github.com/"))
    {
      headers = curl_slist_append(nullptr, ("Authorization: Bearer " + token).constData());
      curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    }

    CURLcode code = curl_easy_perform(curl);
    long httpStatus = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpStatus);
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);

    if (cancelled)
    {
      return {{}, "cancelled"};
    }
    if (code != CURLE_OK)
    {
      return {{}, QString::fromUtf8(errorBuffer[0] ? errorBuffer : curl_easy_strerror(code))};
    }
    if (httpStatus != 200)
    {
      return {{}, QString("HTTP %1").arg(httpStatus)};
    }
    return {transfer.body, {}};
  }
} // namespace ReplayBufferPro
