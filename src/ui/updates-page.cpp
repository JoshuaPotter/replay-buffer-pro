/**
 * @file updates-page.cpp
 * @brief Implementation of the Updates page
 */

#include "ui/updates-page.hpp"
#include "ui/setting-widgets.hpp"

// Qt includes
#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr const char *kLatestReleaseUrl = "https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest";
  } // namespace

  UpdatesPage::UpdatesPage(QWidget *parent) : QWidget(parent)
  {
    checkButton = new QPushButton(moduleText("UpdatesCheck"), this);
    checkButton->setAutoDefault(false);
    auto *header = createSettingRow(moduleText("PropertiesAboutVersion").arg(PLUGIN_VERSION), moduleText("UpdatesNote"), checkButton, this);
    // A screen reader should say what the button shows
    checkButton->setAccessibleName(checkButton->text());

    updateNotice = new Notice(this);
    updateNotice->hide();
    commandRow = createCommandRow();

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(header);
    layout->addWidget(updateNotice);
    layout->addWidget(commandRow);
    layout->addSpacing(4);
    layout->addWidget(createDivider(this));
    layout->addSpacing(4);
    layout->addWidget(createDetailList("UpdatesGoodToKnow", {"UpdatesRestart", "UpdatesSettingsKept"}, this));
    layout->addStretch();

    checker = new UpdateChecker(this);
    installer = new UpdateInstaller(this);
    connect(checkButton, &QPushButton::clicked, this, &UpdatesPage::check);
    connect(checker, &UpdateChecker::finished, this, &UpdatesPage::showCheckResult);
    connect(updateNotice, &Notice::actionClicked, this, &UpdatesPage::install);
    connect(installer, &UpdateInstaller::finished, this, &UpdatesPage::showInstallResult);
    connect(installer, &UpdateInstaller::progressChanged, this, [this](int percent) {
      updateNotice->setMessage(Notice::Tone::Info, percent < 100
                                                     ? moduleText("UpdatesDownloading").arg(percent)
                                                     : moduleText("UpdatesInstalling"));
    });

    if (!UpdateInstaller::pendingVersion().isEmpty())
    {
      showRestartNotice(UpdateInstaller::pendingVersion());
    }
  }

  QWidget *UpdatesPage::createCommandRow()
  {
    auto *row = new QWidget(this);
    commandInput = new QLineEdit(row);
    commandInput->setReadOnly(true);
    commandInput->setAccessibleName(moduleText("UpdatesCommand"));
    auto *copyButton = new QPushButton(moduleText("UpdatesCopy"), row);
    copyButton->setAutoDefault(false);
    connect(copyButton, &QPushButton::clicked, this, [this, copyButton]() {
      QGuiApplication::clipboard()->setText(commandInput->text());
      copyButton->setText(moduleText("UpdatesCopied"));
    });

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(commandInput, 1);
    layout->addWidget(copyButton);
    row->hide();
    return row;
  }

  void UpdatesPage::check()
  {
    checkButton->setEnabled(false);
    checkButton->setText(moduleText("UpdatesChecking"));
    commandRow->hide();
    updateNotice->setAction({});
    updateNotice->setMessage(Notice::Tone::Info, {});
    checker->check();
  }

  void UpdatesPage::showCheckResult(const UpdateChecker::Result &result)
  {
    checkButton->setEnabled(true);
    checkButton->setText(moduleText("UpdatesCheck"));

    if (result.status == UpdateChecker::Result::Status::Failed)
    {
      updateNotice->setMessage(Notice::Tone::Warning, moduleText("UpdatesCheckFailed").arg(result.error));
      return;
    }
    if (result.status == UpdateChecker::Result::Status::UpToDate)
    {
      updateNotice->setMessage(Notice::Tone::Success, moduleText("UpdatesUpToDate"));
      return;
    }

    const QString message = moduleText("UpdatesAvailable").arg(result.latestVersion);
    const QString whatsNew = link(kLatestReleaseUrl, "UpdatesWhatsNew");
    if (!result.requiredObs.isEmpty())
    {
      updateNotice->setMessage(Notice::Tone::Warning, moduleText("UpdatesNeedsObs")
                                                        .arg(result.latestVersion, result.requiredObs));
    }
    else if (!result.package.isValid())
    {
      updateNotice->setMessage(Notice::Tone::Info, message, link(kLatestReleaseUrl, "UpdatesDownload"));
    }
    else if (!result.installation.updatesInPlace())
    {
      updateNotice->setMessage(Notice::Tone::Info,
                               moduleText("UpdatesRunCommand").arg(result.latestVersion), whatsNew);
      commandInput->setText(result.package.command(result.installation.kind));
      commandInput->setCursorPosition(0);
      commandRow->show();
    }
    else
    {
      available = result;
      updateNotice->setMessage(Notice::Tone::Info, message, whatsNew);
      updateNotice->setAction(moduleText("UpdatesUpdateTo").arg(result.latestVersion));
    }
  }

  void UpdatesPage::install()
  {
    checkButton->setEnabled(false);
    updateNotice->setAction({});
    updateNotice->setMessage(Notice::Tone::Info, moduleText("UpdatesDownloading").arg(0));
    installer->install(available.latestVersion, available.package, available.installation);
  }

  void UpdatesPage::showInstallResult(const QString &error)
  {
    if (error.isEmpty())
    {
      showRestartNotice(available.latestVersion);
      return;
    }
    checkButton->setEnabled(true);
    updateNotice->setMessage(Notice::Tone::Warning,
                             moduleText("UpdatesInstallFailed").arg(error, PLUGIN_VERSION),
                             link(kLatestReleaseUrl, "UpdatesDownload"));
  }

  void UpdatesPage::showRestartNotice(const QString &version)
  {
    checkButton->setEnabled(false); // Until OBS restarts, this version can't say what is installed
    updateNotice->setMessage(Notice::Tone::Success, moduleText("UpdatesInstalled").arg(version));
  }
} // namespace ReplayBufferPro
