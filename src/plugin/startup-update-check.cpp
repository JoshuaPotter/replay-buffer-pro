/**
 * @file startup-update-check.cpp
 * @brief Implementation of the update check at startup
 */

#include "plugin/startup-update-check.hpp"
#include "managers/plugin-properties.hpp"
#include "ui/update-dialog.hpp"
#include "utils/logger.hpp"
#include "utils/update-installer.hpp"

// OBS includes
#include <obs-frontend-api.h>

// Qt includes
#include <QApplication>
#include <QMainWindow>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr int kRetryIntervalMs = 5000;
  } // namespace

  StartupUpdateCheck::StartupUpdateCheck(PluginProperties &properties, QObject *parent)
      : QObject(parent), properties(properties)
  {
    showTimer.setInterval(kRetryIntervalMs);
    connect(&showTimer, &QTimer::timeout, this, &StartupUpdateCheck::showDialog);
  }

  void StartupUpdateCheck::start()
  {
    if (checker || !properties.getCheckUpdatesAtStartup())
    {
      return;
    }
    checker = new UpdateChecker(this);
    connect(checker, &UpdateChecker::finished, this, &StartupUpdateCheck::handleResult);
    checker->check();
  }

  void StartupUpdateCheck::stop()
  {
    showTimer.stop();
    delete checker;
    checker = nullptr;
    delete dialog;
  }

  void StartupUpdateCheck::handleResult(const UpdateChecker::Result &result)
  {
    if (result.status != UpdateChecker::Result::Status::UpdateAvailable)
    {
      return;
    }
    if (result.latestVersion.toStdString() == properties.getHiddenUpdate())
    {
      Logger::info("UPDATE CHECK: not shown reason=hidden version=%s", properties.getHiddenUpdate().c_str());
      return;
    }
    available = result;
    showTimer.start();
    showDialog();
  }

  void StartupUpdateCheck::showDialog()
  {
    if (!UpdateInstaller::pendingVersion().isEmpty())
    {
      showTimer.stop(); // Installed from the Updates page in the meantime
      return;
    }
    if (QApplication::activeModalWidget() || obs_frontend_streaming_active() || obs_frontend_recording_active())
    {
      return;
    }
    showTimer.stop();

    dialog = new UpdateDialog(available, static_cast<QMainWindow *>(obs_frontend_get_main_window()));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &UpdateDialog::hideVersion, this, &StartupUpdateCheck::hideVersion);
    dialog->show();
  }

  void StartupUpdateCheck::hideVersion()
  {
    properties.setHiddenUpdate(available.latestVersion.toStdString());
    if (!properties.save())
    {
      Logger::warning("Failed to save the hidden update version");
    }
  }
} // namespace ReplayBufferPro
