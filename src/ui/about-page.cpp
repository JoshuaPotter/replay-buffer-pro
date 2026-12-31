/**
 * @file about-page.cpp
 * @brief Implementation of the About page
 */

#include "ui/about-page.hpp"
#include "ui/setting-widgets.hpp"

// Qt includes
#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

// STL includes
#include <algorithm>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr const char *kWebsiteUrl = "https://replaybufferpro.joshuapotter.net/";
    constexpr const char *kUsageUrl = "https://replaybufferpro.joshuapotter.net/usage/";
    constexpr const char *kChangelogUrl = "https://replaybufferpro.joshuapotter.net/changelog/";
    constexpr const char *kRepoUrl = "https://github.com/JoshuaPotter/replay-buffer-pro";
    constexpr const char *kIssuesUrl = "https://github.com/JoshuaPotter/replay-buffer-pro/issues";
    constexpr const char *kLatestReleaseUrl = "https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest";

    QPushButton *createLinkButton(const char *textKey, const char *url, QWidget *parent)
    {
      auto *button = new QPushButton(moduleText(textKey), parent);
      button->setAutoDefault(false);
      QObject::connect(button, &QPushButton::clicked, parent,
                       [url]() { QDesktopServices::openUrl(QUrl(QString::fromUtf8(url))); });
      return button;
    }
  } // namespace

  AboutPage::AboutPage(QWidget *parent) : QWidget(parent)
  {
    auto *title = new QLabel(moduleText("ReplayBufferPro"), this);
    title->setProperty("class", "text-large"); // OBS theme class
    auto *version = createMutedLabel(moduleText("PropertiesAboutVersion").arg(PLUGIN_VERSION), this);
    checkButton = new QPushButton(moduleText("PropertiesAboutCheckUpdates"), this);
    checkButton->setAutoDefault(false);

    auto *titleText = new QVBoxLayout();
    titleText->setSpacing(2);
    titleText->addWidget(title);
    titleText->addWidget(version);
    auto *header = new QHBoxLayout();
    header->setContentsMargins(0, 0, 0, 4);
    header->addLayout(titleText, 1);
    header->addSpacing(16);
    header->addWidget(checkButton, 0, Qt::AlignVCenter);

    updateNotice = new Notice(this);
    updateNotice->hide();
    commandRow = createCommandRow();

    auto *links = new QLabel(QStringList{link(kUsageUrl, "PropertiesAboutUsage"),
                                         link(kChangelogUrl, "PropertiesAboutChangelog"),
                                         link(kWebsiteUrl, "PropertiesAboutWebsite")}
                               .join("&nbsp;&nbsp;&nbsp;&nbsp;"),
                             this);
    links->setTextFormat(Qt::RichText);
    links->setOpenExternalLinks(true);

    auto *issueButton = createLinkButton("PropertiesAboutIssues", kIssuesUrl, this);
    auto *starButton = createLinkButton("PropertiesAboutStar", kRepoUrl, this);
    auto *issueRow = createSettingRow("PropertiesAboutProblem", "PropertiesAboutLogTip", issueButton, this);
    auto *starRow = createSettingRow("PropertiesAboutEnjoying", "PropertiesAboutStarNote", starButton, this);

    // Alike in width, so their edges line up; a screen reader should say what they show
    const int width = std::max({checkButton->sizeHint().width(), issueButton->sizeHint().width(),
                                starButton->sizeHint().width()});
    for (QPushButton *button : {checkButton, issueButton, starButton})
    {
      button->setMinimumWidth(width);
      button->setAccessibleName(button->text());
    }

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(header);
    layout->addWidget(updateNotice);
    layout->addWidget(commandRow);
    layout->addSpacing(4);
    layout->addWidget(links);
    layout->addSpacing(8);
    layout->addWidget(createDivider(this));
    layout->addSpacing(8);
    layout->addLayout(issueRow);
    layout->addSpacing(8);
    layout->addWidget(createDivider(this));
    layout->addSpacing(8);
    layout->addLayout(starRow);
    layout->addStretch();

    checker = new UpdateChecker(this);
    installer = new UpdateInstaller(this);
    connect(checkButton, &QPushButton::clicked, this, &AboutPage::check);
    connect(checker, &UpdateChecker::finished, this, &AboutPage::showCheckResult);
    connect(updateNotice, &Notice::actionClicked, this, &AboutPage::install);
    connect(installer, &UpdateInstaller::finished, this, &AboutPage::showInstallResult);
    connect(installer, &UpdateInstaller::progressChanged, this, [this](int percent) {
      updateNotice->setMessage(Notice::Tone::Info, percent < 100
                                                     ? moduleText("PropertiesAboutDownloading").arg(percent)
                                                     : moduleText("PropertiesAboutInstalling"));
    });

    if (!UpdateInstaller::pendingVersion().isEmpty())
    {
      showRestartNotice(UpdateInstaller::pendingVersion());
    }
  }

  QWidget *AboutPage::createCommandRow()
  {
    auto *row = new QWidget(this);
    commandInput = new QLineEdit(row);
    commandInput->setReadOnly(true);
    commandInput->setAccessibleName(moduleText("PropertiesAboutCommand"));
    auto *copyButton = new QPushButton(moduleText("PropertiesAboutCopy"), row);
    copyButton->setAutoDefault(false);
    connect(copyButton, &QPushButton::clicked, this, [this, copyButton]() {
      QGuiApplication::clipboard()->setText(commandInput->text());
      copyButton->setText(moduleText("PropertiesAboutCopied"));
    });

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(commandInput, 1);
    layout->addWidget(copyButton);
    row->hide();
    return row;
  }

  void AboutPage::check()
  {
    checkButton->setEnabled(false);
    checkButton->setText(moduleText("PropertiesAboutChecking"));
    commandRow->hide();
    updateNotice->setAction({});
    updateNotice->setMessage(Notice::Tone::Info, {});
    checker->check();
  }

  void AboutPage::showCheckResult(const UpdateChecker::Result &result)
  {
    checkButton->setEnabled(true);
    checkButton->setText(moduleText("PropertiesAboutCheckUpdates"));

    if (result.status == UpdateChecker::Result::Status::Failed)
    {
      updateNotice->setMessage(Notice::Tone::Warning, moduleText("PropertiesAboutCheckFailed").arg(result.error));
      return;
    }
    if (result.status == UpdateChecker::Result::Status::UpToDate)
    {
      updateNotice->setMessage(Notice::Tone::Success, moduleText("PropertiesAboutUpToDate"));
      return;
    }

    const QString message = moduleText("PropertiesAboutUpdateAvailable").arg(result.latestVersion);
    const QString whatsNew = link(kLatestReleaseUrl, "PropertiesAboutWhatsNew");
    if (!result.requiredObs.isEmpty())
    {
      updateNotice->setMessage(Notice::Tone::Warning, moduleText("PropertiesAboutNeedsObs")
                                                        .arg(result.latestVersion, result.requiredObs));
    }
    else if (!result.package.isValid())
    {
      updateNotice->setMessage(Notice::Tone::Info, message, link(kLatestReleaseUrl, "PropertiesAboutDownloadUpdate"));
    }
    else if (!result.installation.updatesInPlace())
    {
      updateNotice->setMessage(Notice::Tone::Info,
                               moduleText("PropertiesAboutRunCommand").arg(result.latestVersion), whatsNew);
      commandInput->setText(result.package.command(result.installation.kind));
      commandInput->setCursorPosition(0);
      commandRow->show();
    }
    else
    {
      available = result;
      updateNotice->setMessage(Notice::Tone::Info, message, whatsNew);
      updateNotice->setAction(moduleText("PropertiesAboutUpdateNow").arg(result.latestVersion));
    }
  }

  void AboutPage::install()
  {
    checkButton->setEnabled(false);
    updateNotice->setAction({});
    updateNotice->setMessage(Notice::Tone::Info, moduleText("PropertiesAboutDownloading").arg(0));
    installer->install(available.latestVersion, available.package, available.installation);
  }

  void AboutPage::showInstallResult(const QString &error)
  {
    if (error.isEmpty())
    {
      showRestartNotice(available.latestVersion);
      return;
    }
    checkButton->setEnabled(true);
    updateNotice->setMessage(Notice::Tone::Warning,
                             moduleText("PropertiesAboutUpdateFailed").arg(error, PLUGIN_VERSION),
                             link(kLatestReleaseUrl, "PropertiesAboutDownloadUpdate"));
  }

  void AboutPage::showRestartNotice(const QString &version)
  {
    checkButton->setEnabled(false); // Until OBS restarts, this version can't say what is installed
    updateNotice->setMessage(Notice::Tone::Success, moduleText("PropertiesAboutUpdated").arg(version));
  }
} // namespace ReplayBufferPro
