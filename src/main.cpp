// OBS includes
#include <obs-module.h>
#include <obs-frontend-api.h>

// Plugin includes
#include "plugin/plugin.hpp"
#include "utils/logger.hpp"
#include "utils/update-installer.hpp"
#include "utils/update-checker.hpp"
#include <QCoreApplication>
#include <QTimer>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("replay-buffer-pro", "en-US")

namespace
{
  ReplayBufferPro::Plugin *pluginInstance = nullptr;
}

static void runTrial();

void obs_module_post_load(void)
{
  ReplayBufferPro::UpdateInstaller::removeLeftovers();
  runTrial();
  pluginInstance = new ReplayBufferPro::Plugin();

  obs_frontend_add_dock_by_id("replay-buffer-pro", "Replay Buffer Pro", pluginInstance);
}

bool obs_module_load(void)
{
  ReplayBufferPro::Logger::info("Plugin loaded");
  return true;
}

// Trial only: RBP_TRIAL=ok|badsum|cancel runs an update without clicks
static void runTrial()
{
  using namespace ReplayBufferPro;
  const QString mode = qEnvironmentVariable("RBP_TRIAL");
  if (mode.isEmpty())
    return;
  auto *checker = new UpdateChecker(qApp);
  QObject::connect(checker, &UpdateChecker::finished, qApp, [mode](const UpdateChecker::Result &found) {
    UpdateChecker::Result result = found;
    Logger::info("TRIAL package=%s kind=%d root=%s", result.package.name.toUtf8().constData(),
                 static_cast<int>(result.installation.kind), result.installation.root.toUtf8().constData());
    if (mode == "badsum")
      result.package.sha256 = QString(64, '0');
    auto *installer = new UpdateInstaller(qApp);
    QObject::connect(installer, &UpdateInstaller::finished, qApp, [](const QString &error) {
      Logger::info("TRIAL done error=\"%s\" pending=%s", error.toUtf8().constData(),
                   UpdateInstaller::pendingVersion().toUtf8().constData());
    });
    installer->install(result.latestVersion, result.package, result.installation);
    if (mode == "cancel")
      QTimer::singleShot(30, qApp, [installer]() { delete installer; Logger::info("TRIAL done cancelled"); });
  });
  QTimer::singleShot(2000, checker, [checker]() { checker->check(); });
}

void obs_module_unload(void)
{
  // The dock widget will be automatically deleted by OBS
  pluginInstance = nullptr;
  ReplayBufferPro::Logger::info("Plugin unloaded");
}
