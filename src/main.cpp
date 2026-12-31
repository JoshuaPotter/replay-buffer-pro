// OBS includes
#include <obs-module.h>
#include <obs-frontend-api.h>

// Plugin includes
#include "plugin/plugin.hpp"
#include "utils/logger.hpp"
#include "utils/update-installer.hpp"
#include <QApplication>
#include <QDir>
#include <QPixmap>
#include <QPushButton>
#include <QTimer>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("replay-buffer-pro", "en-US")

namespace
{
  ReplayBufferPro::Plugin *pluginInstance = nullptr;
}

// Trial only: RBP_TRIAL presses the startup dialog's buttons and saves pictures of it
static void runTrial()
{
  using ReplayBufferPro::Logger;
  const QString mode = qEnvironmentVariable("RBP_TRIAL");
  if (mode.isEmpty())
    return;
  auto *timer = new QTimer(qApp);
  auto press = [](QWidget *dialog, const QString &text) {
    for (auto *button : dialog->findChildren<QPushButton *>())
      if (button->isVisible() && button->isEnabled() && button->text().startsWith(text))
      {
        Logger::info("TRIAL press %s", button->text().toUtf8().constData());
        button->click();
        return true;
      }
    return false;
  };
  auto save = [](QWidget *dialog, const char *name) {
    dialog->grab().save(qEnvironmentVariable("RBP_SHOTS") + "/" + name + ".png");
  };
  QObject::connect(timer, &QTimer::timeout, qApp, [timer, mode, press, save, step = 0, ticks = 0]() mutable {
    QWidget *dialog = nullptr;
    for (auto *widget : QApplication::topLevelWidgets())
      if (widget->isVisible() && widget->inherits("ReplayBufferPro::UpdateDialog"))
        dialog = widget;
    if (!dialog)
      return;
    if (step == 0)
    {
      Logger::info("TRIAL dialog shown");
      step = 1;
    }
    else if (step == 1 && ++ticks > 20)
    {
      save(dialog, "available");
      step = 2;
      if (mode == "later") press(dialog, "Not now");
      if (mode == "hide") press(dialog, "Hide until");
      if (mode == "update" || mode == "cancel") press(dialog, "Update to");
      if (mode == "cancel") Logger::info("TRIAL cancelled=%d", press(dialog, "Cancel"));
    }
    else if (step == 2)
    {
      for (auto *button : dialog->findChildren<QPushButton *>())
        if (button->isVisible() && button->text() == "Close")
        {
          save(dialog, "installed");
          Logger::info("TRIAL dialog says close");
          timer->stop();
        }
    }
  });
  timer->start(50);
}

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

void obs_module_unload(void)
{
  // The dock widget will be automatically deleted by OBS
  pluginInstance = nullptr;
  ReplayBufferPro::Logger::info("Plugin unloaded");
}
