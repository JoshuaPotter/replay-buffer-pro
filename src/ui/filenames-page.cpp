/**
 * @file filenames-page.cpp
 * @brief Implementation of the Filenames page
 */

#include "ui/filenames-page.hpp"
#include "ui/setting-widgets.hpp"
#include "config/config.hpp"
#include "managers/replay-buffer-manager.hpp"
#include "utils/filename-format.hpp"

// Qt includes
#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QOperatingSystemVersion>
#include <QPushButton>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr const char *kTokensUrl = "https://replaybufferpro.joshuapotter.net/custom-filenames/#tokens";

    // OBS reports window titles and programs only there
    bool isWindows()
    {
      return QOperatingSystemVersion::currentType() == QOperatingSystemVersion::Windows;
    }

    std::string textOr(const QLineEdit *input, const char *fallback)
    {
      return input->text().trimmed().isEmpty() ? fallback : input->text().toStdString();
    }

    // A format field with a Reset button, as the hotkey fields have Clear
    QHBoxLayout *createFormatRow(QLineEdit *input, QPushButton *reset, const char *defaultValue)
    {
      input->setCursorPosition(0); // Long text starts at its beginning
      input->setPlaceholderText(defaultValue);
      reset->setAutoDefault(false);
      QObject::connect(reset, &QPushButton::clicked, input, [input, defaultValue]() {
        input->setText(defaultValue);
        input->setFocus();
      });

      auto *row = new QHBoxLayout();
      row->addWidget(input, 1);
      row->addWidget(reset);
      return row;
    }
  } // namespace

  FilenamesPage::FilenamesPage(bool customFilenames, const std::string &filenameTemplate,
                               const std::string &titleFallback, QWidget *parent)
      : QWidget(parent)
  {
    enabledCheckBox = new QCheckBox(moduleText("CustomFilenames"), this);
    enabledCheckBox->setChecked(customFilenames);

    previewLabel = new QLabel(this);
    previewLabel->setTextFormat(Qt::PlainText); // A window title can look like markup
    previewLabel->setWordWrap(true);
    previewLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    previewLabel->setProperty("class", "text-large"); // OBS theme class

    auto *preview = new QVBoxLayout();
    preview->setSpacing(2);
    preview->addWidget(createMutedLabel(moduleText("FilenamePreview"), this));
    preview->addWidget(previewLabel);

    editor = createEditor(filenameTemplate, titleFallback);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(createOption(enabledCheckBox, "CustomFilenamesNote", this));
    layout->addSpacing(4);
    layout->addWidget(createDivider(this));
    layout->addSpacing(4);
    layout->addLayout(preview);
    layout->addWidget(editor);
    layout->addStretch();

    auto onEdit = [this]() {
      refresh();
      emit changed();
    };
    connect(enabledCheckBox, &QCheckBox::toggled, this, onEdit);
    connect(formatInput, &QLineEdit::textChanged, this, onEdit);
    connect(titleInput, &QLineEdit::textChanged, this, onEdit);
    connect(otherToolsNotice, &Notice::actionClicked, this, &FilenamesPage::addTrimmedEnding);
    refresh();
  }

  QWidget *FilenamesPage::createEditor(const std::string &filenameTemplate, const std::string &titleFallback)
  {
    auto *content = new QWidget(this);

    formatInput = new QLineEdit(QString::fromStdString(filenameTemplate), content);
    formatReset = new QPushButton(moduleText("PropertiesReset"), content);

    // Beside the name, because the token buttons fill their row on Windows
    auto *allTokens = new QLabel(link(kTokensUrl, "TokenAll"), content);
    allTokens->setOpenExternalLinks(true);
    auto *formatHeader = new QHBoxLayout();
    formatHeader->addWidget(createSettingName("FilenameFormat", formatInput, content), 1);
    formatHeader->addWidget(allTokens);

    struct Token
    {
      const char *nameKey;
      const char *text;
      const char *tipKey;
      bool windowsOnly;
    };
    constexpr Token TOKENS[] = {
      {"TokenTitle", "%TITLE", "TokenTitleTip", false},
      {"TokenProgram", "%EXECUTABLE", "TokenProgramTip", true},
      {"TokenCaptureSource", "%CAPTURE_SOURCE", "TokenCaptureSourceTip", false},
      {"TokenScene", "%SCENE", "TokenSceneTip", false},
      {"TokenDate", "%CCYY-%MM-%DD", "TokenDateTip", false},
      {"TokenTime", "%hh-%mm-%ss", "TokenTimeTip", false},
    };
    auto *tokenRow = new QHBoxLayout();
    tokenRow->addWidget(createMutedLabel(moduleText("TokenInsert"), content));
    for (const Token &token : TOKENS)
    {
      if (token.windowsOnly && !isWindows())
      {
        continue;
      }
      const QString text = QString::fromUtf8(token.text);
      auto *button = new QPushButton(moduleText(token.nameKey), content);
      button->setAutoDefault(false);
      button->setToolTip(text + "\n" + moduleText(token.tipKey));
      button->setAccessibleDescription(button->toolTip());
      connect(button, &QPushButton::clicked, this, [this, text]() { insertToken(text); });
      tokenRow->addWidget(button);
    }
    tokenRow->addStretch();

    issueNotice = new Notice(content);

    titleInput = new QLineEdit(QString::fromStdString(titleFallback), content);
    titleReset = new QPushButton(moduleText("PropertiesReset"), content);
    titleNote = createMutedLabel(QString(), content);
    auto *titleText = new QVBoxLayout();
    titleText->setSpacing(2);
    titleText->addWidget(createSettingName("TitleFallback", titleInput, content));
    titleText->addWidget(titleNote);

    otherToolsNotice = new Notice(content);
    otherToolsNotice->setAction(moduleText("FilenameAddTrimmed"));

    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 8, 0, 0);
    layout->addLayout(formatHeader);
    layout->addLayout(createFormatRow(formatInput, formatReset, Config::DEFAULT_FILENAME_TEMPLATE));
    layout->addLayout(tokenRow);
    layout->addWidget(issueNotice); // Below the field, so it doesn't move while the user types
    layout->addSpacing(8);
    layout->addLayout(titleText);
    layout->addLayout(createFormatRow(titleInput, titleReset, Config::DEFAULT_TITLE_FALLBACK));
    layout->addSpacing(8);
    layout->addWidget(otherToolsNotice);
    return content;
  }

  bool FilenamesPage::customFilenames() const { return enabledCheckBox->isChecked(); }

  std::string FilenamesPage::filenameTemplate() const
  {
    return textOr(formatInput, Config::DEFAULT_FILENAME_TEMPLATE);
  }

  std::string FilenamesPage::titleFallback() const { return textOr(titleInput, Config::DEFAULT_TITLE_FALLBACK); }

  void FilenamesPage::fillDefaults()
  {
    formatInput->setText(QString::fromStdString(filenameTemplate()));
    titleInput->setText(QString::fromStdString(titleFallback()));
  }

  void FilenamesPage::insertToken(const QString &token)
  {
    formatInput->insert(token); // At the cursor, or over the selection
    formatInput->setFocus();
  }

  void FilenamesPage::addTrimmedEnding()
  {
    formatInput->setText(QString::fromStdString(filenameTemplate()).trimmed() + Config::TRIM_OUTPUT_SUFFIX);
  }

  void FilenamesPage::refresh()
  {
    const bool enabled = customFilenames();
    const std::string format = filenameTemplate();
    const std::string fallback = titleFallback();

    ProgramInfo program;
    const std::string name = ReplayBufferManager::previewName(enabled ? format : std::string(), fallback, &program);
    previewLabel->setText(QString::fromStdString(name));

    editor->setVisible(enabled);
    if (!enabled)
    {
      return;
    }

    refreshIssue(format, fallback, program);
    formatReset->setEnabled(format != Config::DEFAULT_FILENAME_TEMPLATE);

    const bool titleUsed = usesTitle(format);
    titleInput->setEnabled(titleUsed);
    titleReset->setEnabled(titleUsed && fallback != Config::DEFAULT_TITLE_FALLBACK);
    titleNote->setText(moduleText(!titleUsed    ? "TitleFallbackUnused"
                                  : isWindows() ? "TitleFallbackNoteWindows"
                                                : "TitleFallbackNoteOther"));

    const bool endsTrimmed = QString::fromStdString(format).trimmed().endsWith(Config::TRIM_OUTPUT_SUFFIX);
    otherToolsNotice->setMessage(Notice::Tone::Info,
                                 endsTrimmed ? QString() : moduleText("FilenameOtherTools"));
  }

  void FilenamesPage::refreshIssue(const std::string &format, const std::string &fallback,
                                   const ProgramInfo &program)
  {
    const FilenameTokens tokens{program.title, program.executable, program.captureSource, program.scene};
    const FilenameIssue issue = checkFilenameFormat(format, fallback, tokens);
    const QString token = QString::fromStdString(issue.token);

    switch (issue.kind)
    {
    case FilenameIssue::Kind::None:
      issueNotice->setMessage(Notice::Tone::Info, QString());
      break;
    case FilenameIssue::Kind::WrongCase:
      issueNotice->setMessage(Notice::Tone::Warning, moduleText("FilenameWrongCase").arg(token));
      break;
    case FilenameIssue::Kind::Unknown:
      if (token == "%EXECUTABLE" && !isWindows())
      {
        issueNotice->setMessage(Notice::Tone::Warning, moduleText("FilenameWindowsOnly").arg(token));
      }
      else
      {
        issueNotice->setMessage(Notice::Tone::Info, moduleText("FilenameNothingCaptured").arg(token));
      }
      break;
    }
  }
} // namespace ReplayBufferPro
