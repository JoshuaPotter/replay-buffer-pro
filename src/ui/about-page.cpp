/**
 * @file about-page.cpp
 * @brief Implementation of the About page
 */

#include "ui/about-page.hpp"
#include "ui/setting-widgets.hpp"

// Qt includes
#include <QDesktopServices>
#include <QLabel>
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
    const int width = std::max(issueButton->sizeHint().width(), starButton->sizeHint().width());
    for (QPushButton *button : {issueButton, starButton})
    {
      button->setMinimumWidth(width);
      button->setAccessibleName(button->text());
    }

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(6);
    layout->addWidget(title);
    layout->addWidget(version);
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
  }
} // namespace ReplayBufferPro
