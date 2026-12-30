/**
 * @file http-get.hpp
 * @brief Blocking HTTPS download for worker threads
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QByteArray>
#include <QString>

// STL includes
#include <atomic>
#include <functional>

namespace ReplayBufferPro
{
  struct HttpResult
  {
    QByteArray body;
    QString error; ///< Short reason, empty when the server answered 200

    bool ok() const { return error.isEmpty(); }
  };

  /**
   * @brief Fetches a URL with OBS's own libcurl; blocks, so never call it on the main thread
   * @param maxBytes Aborts a larger response
   * @param timeoutSeconds Limit for the whole transfer
   * @param cancelled Checked during the transfer, so setting it aborts without waiting out the timeout
   * @param progress Called with the bytes received so far
   */
  HttpResult httpGet(const QString &url, size_t maxBytes, long timeoutSeconds, const std::atomic<bool> &cancelled,
                     const std::function<void(qint64)> &progress = nullptr);
} // namespace ReplayBufferPro
