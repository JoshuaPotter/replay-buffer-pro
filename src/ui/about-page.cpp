/**
 * @file about-page.cpp
 * @brief Implementation of the About page
 */

#include "ui/about-page.hpp"
#include "ui/setting-widgets.hpp"

// Qt includes
#include <QDesktopServices>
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
    auto *websiteButton = createLinkButton("PropertiesAboutWebsite", kWebsiteUrl, this);
    auto *usageButton = createLinkButton("PropertiesAboutUsage", kUsageUrl, this);
    auto *issueButton = createLinkButton("PropertiesAboutIssues", kIssuesUrl, this);
    auto *starButton = createLinkButton("PropertiesAboutStar", kRepoUrl, this);

    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addLayout(createSettingRow(moduleText("ReplayBufferPro"),
                                       moduleText("PropertiesAboutVersion").arg(PLUGIN_VERSION), websiteButton, this));
    layout->addWidget(createDivider(this));
    layout->addLayout(createSettingRow("PropertiesAboutHelp", "PropertiesAboutHelpNote", usageButton, this));
    layout->addWidget(createDivider(this));
    layout->addLayout(createSettingRow("PropertiesAboutProblem", "PropertiesAboutLogTip", issueButton, this));
    layout->addWidget(createDivider(this));
    layout->addLayout(createSettingRow("PropertiesAboutEnjoying", "PropertiesAboutStarNote", starButton, this));
    layout->addStretch();

    // Alike in width, so their edges line up; a screen reader should say what they show
    const auto buttons = {websiteButton, usageButton, issueButton, starButton};
    int width = 0;
    for (const QPushButton *button : buttons)
    {
      width = std::max(width, button->sizeHint().width());
    }
    for (QPushButton *button : buttons)
    {
      button->setMinimumWidth(width);
      button->setAccessibleName(button->text());
    }
  }
} // namespace ReplayBufferPro
