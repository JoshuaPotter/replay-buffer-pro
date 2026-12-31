/**
 * @file new-version-section.cpp
 * @brief Implementation of the new version section
 */

#include "ui/new-version-section.hpp"
#include "ui/setting-widgets.hpp"

// Qt includes
#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr const char *kLatestReleaseUrl = "https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest";
    constexpr const char *kChangelogUrl = "https://replaybufferpro.joshuapotter.net/changelog/";
    constexpr int kListIndent = 16;
    constexpr size_t kMaxEntries = 5; // The full changelog is a link away

    QString displayDate(const std::string &isoDate)
    {
      const QDate date = QDate::fromString(QString::fromStdString(isoDate), Qt::ISODate);
      return date.isValid() ? QLocale().toString(date, "d MMMM yyyy") : QString();
    }

    /**
     * @brief Renders the changelog's Markdown with lists close to the edge, which a label can't do itself
     */
    QString toRichText(const QString &markdown, const QFont &font)
    {
      QTextDocument document;
      document.setDefaultFont(font);
      document.setMarkdown(markdown);
      for (QTextBlock block = document.begin(); block.isValid(); block = block.next())
      {
        if (QTextList *list = block.textList())
        {
          QTextListFormat listFormat = list->format();
          listFormat.setIndent(0);
          list->setFormat(listFormat);
          QTextBlockFormat blockFormat = block.blockFormat();
          blockFormat.setLeftMargin(kListIndent);
          QTextCursor(block).setBlockFormat(blockFormat);
        }
      }
      return document.toHtml();
    }
  } // namespace

  NewVersionSection::NewVersionSection(QWidget *parent) : QWidget(parent)
  {
    title = new QLabel(this);
    title->setWordWrap(true);
    status = new QLabel(this);
    status->setWordWrap(true);
    status->setOpenExternalLinks(true);
    updateButton = new QPushButton(this);
    updateButton->setProperty("class", "button-primary");
    updateButton->setAutoDefault(false);
    connect(updateButton, &QPushButton::clicked, this, &NewVersionSection::updateClicked);
    progress = new QProgressBar(this);
    progress->setTextVisible(false);
    progress->setFixedHeight(6);
    progress->hide();
    commandRow = createCommandRow();
    changes = createChanges();

    auto *text = new QVBoxLayout();
    text->setSpacing(4);
    text->addWidget(title);
    text->addWidget(status);
    auto *header = new QHBoxLayout();
    header->addLayout(text, 1);
    header->addSpacing(16);
    header->addWidget(updateButton, 0, Qt::AlignVCenter);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addWidget(createDivider(this));
    layout->addLayout(header);
    layout->addWidget(progress);
    layout->addWidget(commandRow);
    layout->addWidget(changes);
  }

  QWidget *NewVersionSection::createCommandRow()
  {
    auto *row = new QWidget(this);
    commandInput = new QLineEdit(row);
    commandInput->setReadOnly(true);
    commandInput->setAccessibleName(moduleText("UpdatesCommand"));
    copyButton = new QPushButton(moduleText("UpdatesCopy"), row);
    copyButton->setAutoDefault(false);
    connect(copyButton, &QPushButton::clicked, this, [this]() {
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

  QWidget *NewVersionSection::createChanges()
  {
    auto *content = new QWidget(this);
    auto *heading = new QLabel(moduleText("UpdatesWhatsNew"), content);
    auto *full = new QLabel(link(kChangelogUrl, "UpdatesFullChangelog"), content);
    full->setTextFormat(Qt::RichText);
    full->setOpenExternalLinks(true);
    auto *top = new QHBoxLayout();
    top->addWidget(heading, 1);
    top->addWidget(full);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(createDivider(content));
    layout->addLayout(top);
    changesList = new QVBoxLayout();
    changesList->setSpacing(6);
    layout->addLayout(changesList);
    content->hide();
    return content;
  }

  void NewVersionSection::setStatus(const QString &text, const char *themeClass, const QString &link)
  {
    if (status->property("class").toString() != themeClass)
    {
      status->setProperty("class", themeClass);
      status->style()->unpolish(status); // The theme matches the class only when a widget is polished
      status->style()->polish(status);
    }
    status->setTextFormat(link.isEmpty() ? Qt::PlainText : Qt::RichText);
    status->setText(link.isEmpty() ? text : text.toHtmlEscaped() + " " + link);
  }

  void NewVersionSection::setChanges(const std::vector<ChangelogEntry> &entries)
  {
    while (QLayoutItem *item = changesList->takeAt(0))
    {
      delete item->widget();
      delete item;
    }
    for (size_t i = 0; i < entries.size() && i < kMaxEntries; i++)
    {
      if (entries.size() > 1) // A single one is already named above
      {
        const QString date = displayDate(entries[i].date);
        const QString heading = QString::fromStdString(entries[i].version) + (date.isEmpty() ? "" : " · " + date);
        if (i > 0)
        {
          changesList->addSpacing(12);
        }
        changesList->addWidget(new QLabel(heading, changes));
      }
      auto *body = new QLabel(changes); // Not muted: that gray is hard to read in some OBS themes
      body->setWordWrap(true);
      body->setTextFormat(Qt::RichText);
      body->setOpenExternalLinks(true);
      body->setTextInteractionFlags(Qt::TextBrowserInteraction);
      body->ensurePolished(); // For the theme's font
      body->setText(toRichText(QString::fromStdString(entries[i].body), body->font()));
      changesList->addWidget(body);
    }
    changes->setVisible(!entries.empty());
  }

  void NewVersionSection::showAvailable(const UpdateChecker::Result &result)
  {
    version = result.latestVersion;
    title->setText(moduleText("UpdatesAvailable").arg(version));
    progress->hide();
    updateButton->hide();
    commandRow->hide();
    setChanges(result.changes);

    if (!result.requiredObs.isEmpty())
    {
      setStatus(moduleText("UpdatesNeedsObs").arg(result.requiredObs), "text-warning");
    }
    else if (!result.package.isValid())
    {
      setStatus(moduleText("UpdatesByHand"), "text-muted", link(kLatestReleaseUrl, "UpdatesDownload"));
    }
    else if (!result.installation.updatesInPlace())
    {
      setStatus(moduleText("UpdatesRunCommand"));
      commandInput->setText(result.package.command(result.installation.kind));
      commandInput->setCursorPosition(0);
      copyButton->setText(moduleText("UpdatesCopy"));
      commandRow->show();
    }
    else
    {
      setStatus(moduleText("UpdatesRestart"));
      updateButton->setText(moduleText("UpdatesUpdateTo").arg(version));
      updateButton->setEnabled(true);
      updateButton->show();
    }
    show();
  }

  void NewVersionSection::showProgress(int percent)
  {
    updateButton->setEnabled(false);
    progress->setValue(percent);
    progress->show();
    setStatus(percent < 100 ? moduleText("UpdatesDownloading").arg(percent) : moduleText("UpdatesInstalling"));
  }

  void NewVersionSection::showFailed(const QString &error)
  {
    updateButton->setEnabled(true); // To try again
    progress->hide();
    setStatus(moduleText("UpdatesInstallFailed").arg(error, PLUGIN_VERSION), "text-warning",
              link(kLatestReleaseUrl, "UpdatesDownload"));
  }

  void NewVersionSection::showInstalled(const QString &installed)
  {
    title->setText(moduleText("UpdatesInstalled").arg(installed));
    updateButton->hide();
    progress->hide();
    commandRow->hide();
    setStatus(moduleText("UpdatesRestartNow"), "text-success");
    show();
  }
} // namespace ReplayBufferPro
