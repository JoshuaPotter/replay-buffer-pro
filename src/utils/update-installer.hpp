/**
 * @file update-installer.hpp
 * @brief Downloads a release and puts it in place of the running plugin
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

// Local includes
#include "utils/update-package.hpp"

namespace ReplayBufferPro
{
  /**
   * @brief Installs an update on a worker thread, for the next time OBS starts
   *
   * Runs only when install() is called. The download must match GitHub's
   * checksum. The running plugin's files are renamed, never overwritten, and
   * put back if any step fails, so the current version keeps working.
   * Destroying the installer aborts a download in flight and waits for the
   * worker to stop.
   */
  class UpdateInstaller : public QObject
  {
    Q_OBJECT

  public:
    explicit UpdateInstaller(QObject *parent = nullptr);
    ~UpdateInstaller() override;

    /**
     * @brief Starts installing; ignored while running. Finishes at once if an update already waits for a restart
     */
    void install(const QString &version, const UpdatePackage &package, const Installation &installation);

    /**
     * @brief The version that loads when OBS restarts; empty if none was installed in this session
     */
    static QString pendingVersion();

    /**
     * @brief Deletes what an earlier update left behind; call once when the plugin loads
     */
    static void removeLeftovers();

  signals:
    void progressChanged(int percent);
    /**
     * @param error Short reason, empty when the update is in place
     */
    void finished(const QString &error);

  private:
    std::thread worker;
    std::atomic<bool> cancelled{false};
    bool running = false;

    QString run(const UpdatePackage &package, const Installation &installation);
  };
} // namespace ReplayBufferPro
