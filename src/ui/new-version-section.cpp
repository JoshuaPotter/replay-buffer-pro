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
    constexpr int kChangeSpacing = 10;
    constexpr size_t kMaxEntries = 5; // The full changelog is a link away

    QString displayDate(const std::string &isoDate)
    {
      const QDate date = QDate::fromString(QString::fromStdString(isoDate), Qt::ISODate);
      return date.isValid() ? QLocale().toString(date, "d MMMM yyyy") : QString();
    }

    /**
     * @brief Length of the bold name that opens a changelog bullet ("**Name.** What it does"), or 0
     */
    int nameLength(const QTextBlock &block)
    {
      int length = 0;
      int end = 0; // Of the last bold part
      for (auto it = block.begin(); !it.atEnd(); ++it)
      {
        const QTextCharFormat format = it.fragment().charFormat();
        const bool bold = format.fontWeight() >= QFont::Bold;
        if (!bold && !format.fontFixedPitch()) // Code inside a name isn't bold
        {
          break;
        }
        length += it.fragment().length();
        end = bold ? length : end;
      }
      return block.text().left(end).endsWith('.') && end < block.length() - 1 ? end : 0;
    }

    /**
     * @brief Puts a change's name on its own line in the heading color, over what it does
     */
    void splitName(const QTextBlock &block, int length, const QColor &nameColor)
    {
      QTextCursor cursor(block);
      cursor.setPosition(block.position() + length - 1);
      cursor.setPosition(block.position() + length + 1, QTextCursor::KeepAnchor); // The period and the space after it
      cursor.insertText(QString(QChar::LineSeparator));

      cursor.setPosition(block.position());
      cursor.setPosition(block.position() + length - 1, QTextCursor::KeepAnchor);
      QTextCharFormat name;
      name.setForeground(nameColor);
      name.setFontWeight(QFont::Normal);
      cursor.mergeCharFormat(name);
    }

    /**
     * @brief Renders a changelog entry's Markdown: named changes like the settings rows, other bullets as a list
     */
    QString toRichText(const QString &markdown, const QFont &font, const QColor &nameColor)
    {
      QTextDocument document;
      document.setDefaultFont(font);
      document.setMarkdown(markdown);
      for (QTextBlock block = document.begin(); block.isValid(); block = block.next())
      {
        QTextList *list = block.textList();
        if (!list)
        {
          continue;
        }
        QTextListFormat listFormat = list->format();
        listFormat.setIndent(0);
        list->setFormat(listFormat);
        QTextBlockFormat blockFormat = block.blockFormat();
        if (const int length = nameLength(block))
        {
          list->remove(block);
          splitName(block, length, nameColor);
          blockFormat = QTextBlockFormat();
          blockFormat.setTopMargin(kChangeSpacing);
        }
        else
        {
          blockFormat.setLeftMargin(kListIndent);
        }
        QTextCursor(block).setBlockFormat(blockFormat);
      }
      return document.toHtml();
    }
  } // namespace

  NewVersionSection::NewVersionSection(QWidget *parent) : QWidget(parent)
  {
    title = new QLabel(this);
    title->setWordWrap(true);
    status = new ThemedLabel({}, "text-muted", this);
    status->setOpenExternalLinks(true);
    updateButton = new QPushButton(this);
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
    status->setThemeClass(themeClass);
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
    const QColor headingColor = window()->palette().color(QPalette::WindowText);
    for (size_t i = 0; i < entries.size() && i < kMaxEntries; i++)
    {
      if (entries.size() > 1) // A single one is already named above
      {
        const QString date = displayDate(entries[i].date);
        const QString version = QString::fromStdString(entries[i].version).toHtmlEscaped();
        QLabel *heading = createMutedLabel(
          QString("<b style=\"color: %1\">%2</b>&nbsp;&nbsp;%3").arg(headingColor.name(), version, date), changes);
        heading->setTextFormat(Qt::RichText);
        if (i > 0)
        {
          changesList->addSpacing(16);
        }
        changesList->addWidget(heading);
      }
      QLabel *body = createMutedLabel({}, changes);
      body->setTextFormat(Qt::RichText);
      body->setOpenExternalLinks(true);
      body->setTextInteractionFlags(Qt::TextBrowserInteraction);
      body->ensurePolished(); // For the theme's font
      body->setText(toRichText(QString::fromStdString(entries[i].body), body->font(), headingColor));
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
