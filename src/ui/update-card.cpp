/**
 * @file update-card.cpp
 * @brief Implementation of the box for a new version
 */

#include "ui/update-card.hpp"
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

  UpdateCard::UpdateCard(QWidget *parent) : QFrame(parent)
  {
    setProperty("class", "frame-notice"); // OBS theme class
    setStyleSheet("QLabel { padding: 0; }"); // That class spaces labels for a single line of text

    title = new QLabel(this);
    title->setProperty("class", "text-title");
    title->setWordWrap(true);
    status = new QLabel(this);
    status->setWordWrap(true);
    status->setOpenExternalLinks(true);
    updateButton = new QPushButton(this);
    updateButton->setProperty("class", "button-primary");
    updateButton->setAutoDefault(false);
    connect(updateButton, &QPushButton::clicked, this, &UpdateCard::updateClicked);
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
    header->addWidget(updateButton, 0, Qt::AlignTop);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(10);
    layout->addLayout(header);
    layout->addWidget(progress);
    layout->addWidget(commandRow);
    layout->addWidget(changes);
  }

  QWidget *UpdateCard::createCommandRow()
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

  QWidget *UpdateCard::createChanges()
  {
    auto *content = new QWidget(this);
    auto *heading = new QLabel(moduleText("UpdatesWhatsNew"), content);
    heading->setProperty("class", "text-bold");
    auto *full = new QLabel(link(kChangelogUrl, "UpdatesFullChangelog"), content);
    full->setTextFormat(Qt::RichText);
    full->setOpenExternalLinks(true);
    changesText = new QLabel(content);
    changesText->setTextFormat(Qt::RichText);
    changesText->setWordWrap(true);
    changesText->setOpenExternalLinks(true);
    changesText->setTextInteractionFlags(Qt::TextBrowserInteraction);

    auto *top = new QHBoxLayout();
    top->addWidget(heading, 1);
    top->addWidget(full);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(createDivider(content));
    layout->addLayout(top);
    layout->addWidget(changesText);
    content->hide();
    return content;
  }

  void UpdateCard::setStatus(const QString &text, const char *themeClass, const QString &link)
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

  void UpdateCard::setChanges(const std::vector<ChangelogEntry> &entries)
  {
    QStringList sections;
    for (size_t i = 0; i < entries.size() && i < kMaxEntries; i++)
    {
      const QString body = QString::fromStdString(entries[i].body);
      if (entries.size() == 1)
      {
        sections << body; // The title already names the version
        continue;
      }
      const QString date = displayDate(entries[i].date);
      sections << QString("**%1**%2").arg(QString::fromStdString(entries[i].version), date.isEmpty() ? "" : " · " + date)
               << body;
    }
    changesText->ensurePolished(); // For the theme's font
    changesText->setText(toRichText(sections.join("\n\n"), changesText->font()));
    changes->setVisible(!sections.isEmpty());
  }

  void UpdateCard::showAvailable(const UpdateChecker::Result &result)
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

  void UpdateCard::showProgress(int percent)
  {
    updateButton->setEnabled(false);
    progress->setValue(percent);
    progress->show();
    setStatus(percent < 100 ? moduleText("UpdatesDownloading").arg(percent) : moduleText("UpdatesInstalling"));
  }

  void UpdateCard::showFailed(const QString &error)
  {
    updateButton->setEnabled(true); // To try again
    progress->hide();
    setStatus(moduleText("UpdatesInstallFailed").arg(error, PLUGIN_VERSION), "text-warning",
              link(kLatestReleaseUrl, "UpdatesDownload"));
  }

  void UpdateCard::showInstalled(const QString &installed)
  {
    title->setText(moduleText("UpdatesInstalled").arg(installed));
    updateButton->hide();
    progress->hide();
    commandRow->hide();
    setStatus(moduleText("UpdatesRestartNow"), "text-success");
    show();
  }
} // namespace ReplayBufferPro
