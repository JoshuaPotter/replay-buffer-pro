/**
 * @file updates-page.cpp
 * @brief Implementation of the Updates page
 */

#include "ui/updates-page.hpp"
#include "ui/setting-widgets.hpp"
#include "ui/update-card.hpp"

// Qt includes
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  UpdatesPage::UpdatesPage(QWidget *parent) : QWidget(parent)
  {
    checkButton = new QPushButton(moduleText("UpdatesCheck"), this);
    checkButton->setAutoDefault(false);
    auto *header = createSettingRow(moduleText("PropertiesAboutVersion").arg(PLUGIN_VERSION),
                                    moduleText("UpdatesNote"), checkButton, this);
    checkButton->setAccessibleName(checkButton->text()); // Not the version, which names the row
    checkNotice = new Notice(this);
    checkNotice->hide();
    card = new UpdateCard(this);
    card->hide();

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addLayout(header);
    layout->addWidget(checkNotice);
    layout->addWidget(card);
    layout->addStretch();

    checker = new UpdateChecker(this);
    installer = new UpdateInstaller(this);
    connect(checkButton, &QPushButton::clicked, this, &UpdatesPage::check);
    connect(checker, &UpdateChecker::finished, this, &UpdatesPage::showCheckResult);
    connect(card, &UpdateCard::updateClicked, this, &UpdatesPage::install);
    connect(installer, &UpdateInstaller::progressChanged, card, &UpdateCard::showProgress);
    connect(installer, &UpdateInstaller::finished, this, &UpdatesPage::showInstallResult);

    const QString pending = UpdateInstaller::pendingVersion();
    if (!pending.isEmpty())
    {
      checkButton->setEnabled(false);
      card->showInstalled(pending);
    }
  }

  void UpdatesPage::check()
  {
    checkButton->setEnabled(false);
    checkButton->setText(moduleText("UpdatesChecking"));
    checkNotice->hide();
    card->hide();
    checker->check();
  }

  void UpdatesPage::showCheckResult(const UpdateChecker::Result &result)
  {
    checkButton->setEnabled(true);
    checkButton->setText(moduleText("UpdatesCheck"));
    switch (result.status)
    {
    case UpdateChecker::Result::Status::UpToDate:
      checkNotice->setMessage(Notice::Tone::Success, moduleText("UpdatesUpToDate"));
      break;
    case UpdateChecker::Result::Status::UpdateAvailable:
      available = result;
      card->showAvailable(result);
      break;
    case UpdateChecker::Result::Status::Failed:
      checkNotice->setMessage(Notice::Tone::Warning, moduleText("UpdatesCheckFailed").arg(result.error));
      break;
    }
  }

  void UpdatesPage::install()
  {
    checkButton->setEnabled(false);
    card->showProgress(0);
    installer->install(available.latestVersion, available.package, available.installation);
  }

  void UpdatesPage::showInstallResult(const QString &error)
  {
    if (error.isEmpty())
    {
      card->showInstalled(available.latestVersion); // Checking stays off until OBS restarts
      return;
    }
    checkButton->setEnabled(true);
    card->showFailed(error);
  }
} // namespace ReplayBufferPro
