/**
 * @file update-checker.hpp
 * @brief Asks GitHub for the plugin's latest release
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QObject>
#include <QString>

// STL includes
#include <atomic>
#include <thread>
#include <vector>

// Local includes
#include "utils/changelog.hpp"
#include "utils/update-package.hpp"

class QJsonObject;

namespace ReplayBufferPro
{
  /**
   * @brief Fetches the latest GitHub release on a worker thread and compares
   *        it with PLUGIN_VERSION
   *
   * Runs only when check() is called: by the Updates page's button, or by
   * StartupUpdateCheck when the user has turned that on.
   * finished() is emitted on the thread that owns the checker. Destroying the
   * checker aborts a request in flight and waits for the worker to stop.
   */
  class UpdateChecker : public QObject
  {
    Q_OBJECT

  public:
    struct Result
    {
      enum class Status
      {
        UpToDate,
        UpdateAvailable,
        Failed
      };

      Status status = Status::Failed;
      QString latestVersion; ///< Release tag without its leading "v"
      QString error;         ///< Short reason when status is Failed

      // Set when status is UpdateAvailable
      Installation installation;
      UpdatePackage package; ///< This installation's file; invalid if the user has to download it themselves
      QString requiredObs;   ///< Set when the release needs a later OBS than this one
      std::vector<ChangelogEntry> changes; ///< Every release since this version; empty if they couldn't be read
    };

    explicit UpdateChecker(QObject *parent = nullptr);
    ~UpdateChecker() override;

    /**
     * @brief Starts a check; ignored while one is already running
     */
    void check();

  signals:
    void finished(const ReplayBufferPro::UpdateChecker::Result &result);

  private:
    std::thread worker;
    std::atomic<bool> cancelled{false};
    bool running = false;

    Result fetchLatest();

    /**
     * @brief Fills in how this installation can get the release
     */
    void findPackage(Result &result, const QJsonObject &release, const QString &tag);
  };

} // namespace ReplayBufferPro
