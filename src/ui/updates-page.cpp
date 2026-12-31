/**
 * @file updates-page.cpp
 * @brief Implementation of the Updates page
 */

#include "ui/updates-page.hpp"
#include "ui/setting-widgets.hpp"
#include "ui/new-version-section.hpp"
#include "utils/update-installer.hpp"

// Qt includes
#include <QCheckBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  UpdatesPage::UpdatesPage(bool checkAtStartup, QWidget *parent) : QWidget(parent)
  {
    checkButton = new QPushButton(moduleText("UpdatesCheck"), this);
    checkButton->setAutoDefault(false);
    checkStatus = createMutedLabel(moduleText("UpdatesNote"), this);
    auto *header = createSettingRow(moduleText("PropertiesAboutVersion").arg(PLUGIN_VERSION),
                                    checkStatus, checkButton, this);
    checkButton->setAccessibleName(checkButton->text()); // Not the version, which names the row
    startupInput = new QCheckBox(moduleText("UpdatesAtStartup"), this);
    startupInput->setChecked(checkAtStartup);
    connect(startupInput, &QCheckBox::toggled, this, &UpdatesPage::changed);
    newVersion = new NewVersionSection(this);
    newVersion->hide();

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addLayout(header);
    layout->addWidget(createDivider(this));
    layout->addLayout(createOption(startupInput, "UpdatesAtStartupNote", this));
    layout->addWidget(newVersion);
    layout->addStretch();

    checker = new UpdateChecker(this);
    connect(checkButton, &QPushButton::clicked, this, &UpdatesPage::check);
    connect(checker, &UpdateChecker::finished, this, &UpdatesPage::showCheckResult);
    connect(newVersion, &NewVersionSection::installStarted, checkButton, [this]() { checkButton->setEnabled(false); });
    // Checking stays off until OBS restarts once an update is in place
    connect(newVersion, &NewVersionSection::installFinished, checkButton,
            [this](bool installed) { checkButton->setEnabled(!installed); });

    const QString pending = UpdateInstaller::pendingVersion();
    if (!pending.isEmpty())
    {
      checkButton->setEnabled(false);
      newVersion->showInstalled(pending);
    }
  }

  void UpdatesPage::check()
  {
    checkButton->setEnabled(false);
    checkButton->setText(moduleText("UpdatesChecking"));
    checkStatus->setMessage(moduleText("UpdatesNote"));
    newVersion->hide();
    checker->check();
  }

  void UpdatesPage::showCheckResult(const UpdateChecker::Result &result)
  {
    checkButton->setEnabled(true);
    checkButton->setText(moduleText("UpdatesCheck"));
    switch (result.status)
    {
    case UpdateChecker::Result::Status::UpToDate:
      checkStatus->setMessage(moduleText("UpdatesUpToDate"), "text-success");
      break;
    case UpdateChecker::Result::Status::UpdateAvailable:
      newVersion->showAvailable(result);
      break;
    case UpdateChecker::Result::Status::Failed:
      checkStatus->setMessage(moduleText("UpdatesCheckFailed").arg(result.error), "text-warning");
      break;
    }
  }

  bool UpdatesPage::checkAtStartup() const { return startupInput->isChecked(); }
} // namespace ReplayBufferPro
