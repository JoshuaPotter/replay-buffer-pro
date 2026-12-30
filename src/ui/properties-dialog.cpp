/**
 * @file properties-dialog.cpp
 * @brief Implementation of the Replay Buffer Pro properties window
 */

#include "ui/properties-dialog.hpp"
#include "ui/filenames-page.hpp"
#include "ui/hotkey-edit.hpp"
#include "ui/instant-replay-page.hpp"
#include "ui/save-method-page.hpp"
#include "ui/setting-widgets.hpp"
#include "config/config.hpp"
#include "utils/duration-format.hpp"
#include "utils/update-checker.hpp"

// OBS includes
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/config-file.h>
#include <util/dstr.h>

// Qt includes
#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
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
    constexpr int kMaxLabelLength = 40;
    constexpr int kMinimumWidth = 800;
    constexpr int kMinimumHeight = 360;
    constexpr int kDefaultWidth = 820;
    constexpr int kDefaultHeight = 600;

    // OBS turns hotkeys back on with OBSApp::UpdateHotkeyFocusSetting(), which
    // the frontend API does not export. This applies the same rule from the
    // same "Hotkey focus behavior" setting.
    void restoreHotkeyPress()
    {
      config_t *config = obs_frontend_get_user_config();
      const char *focusType = config ? config_get_string(config, "General", "HotkeyFocusType") : nullptr;
      bool inFocus = QGuiApplication::applicationState() == Qt::ApplicationActive;
      const char *disabledType = inFocus ? "DisableHotkeysInFocus" : "DisableHotkeysOutOfFocus";
      obs_hotkey_enable_background_press(!focusType || astrcmpi(focusType, disabledType) != 0);
    }
  } // namespace

  PropertiesDialog::PropertiesDialog(const PluginProperties &properties,
                                     const std::vector<obs_key_combination_t> &hotkeys, Page page, QWidget *parent)
      : QDialog(parent), properties(properties)
  {
    setWindowTitle(obs_module_text("PropertiesTitle"));
    // Opens at a fixed size and is freely resizable; a page scrolls when it is
    // taller than the window
    setMinimumSize(kMinimumWidth, kMinimumHeight);
    resize(kDefaultWidth, kDefaultHeight);

    pageList = new QListWidget(this);
    pageList->setFixedWidth(160);
    pages = new QStackedWidget(this);

    // In the order of Page
    addPage("PropertiesPageSaveButtons", [&](QWidget *parent) {
      return createSaveButtonsPage(properties.getButtons(), hotkeys, parent);
    });
    addPage("PropertiesPageSaveMethod", [&](QWidget *parent) {
      return saveMethodPage = new SaveMethodPage(properties.getInMemoryClips(), parent);
    });
    addPage("PropertiesPageFilenames", [&](QWidget *parent) {
      return filenamesPage = new FilenamesPage(properties.getCustomFilenames(), properties.getFilenameTemplate(),
                                               properties.getTitleFallback(), parent);
    });
    addPage("PropertiesPageInstantReplay", [&](QWidget *parent) {
      return instantReplayPage = new InstantReplayPage(properties.getClipTarget(), parent);
    });
    addPage("PropertiesPageAbout", [&](QWidget *parent) { return createAboutPage(parent); });
    appliedClipTarget = instantReplayPage->clipTarget();

    connect(pageList, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);
    pageList->setCurrentRow(static_cast<int>(page));

    auto *buttonBox = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    buttonBox->button(QDialogButtonBox::Ok)->setText(obs_module_text("PropertiesOk"));
    buttonBox->button(QDialogButtonBox::Cancel)->setText(obs_module_text("PropertiesCancel"));
    buttonBox->button(QDialogButtonBox::Apply)->setText(obs_module_text("PropertiesApply"));
    connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() {
      apply();
      accept();
    });
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    applyButton = buttonBox->button(QDialogButtonBox::Apply);
    connect(applyButton, &QPushButton::clicked, this, &PropertiesDialog::apply);

    connect(saveMethodPage, &SaveMethodPage::changed, this, &PropertiesDialog::updateApplyButton);
    connect(filenamesPage, &FilenamesPage::changed, this, &PropertiesDialog::updateApplyButton);
    connect(instantReplayPage, &InstantReplayPage::changed, this, &PropertiesDialog::updateApplyButton);
    connect(buttonCountInput, QOverload<int>::of(&QSpinBox::valueChanged), this, &PropertiesDialog::updateApplyButton);
    for (const ButtonRow &row : buttonRows)
    {
      connect(row.duration, QOverload<int>::of(&QSpinBox::valueChanged), this, &PropertiesDialog::updateApplyButton);
      connect(row.label, &QLineEdit::textChanged, this, &PropertiesDialog::updateApplyButton);
    }
    for (HotkeyEdit *hotkeyEdit : hotkeyInputs)
    {
      connect(hotkeyEdit, &QLineEdit::textChanged, this, &PropertiesDialog::updateApplyButton);
    }
    updateApplyButton();

    auto *contentLayout = new QHBoxLayout();
    contentLayout->addWidget(pageList);
    contentLayout->addWidget(pages, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(contentLayout, 1);
    layout->addWidget(buttonBox);

    // OBS's Settings window disables hotkeys for as long as it is open
    obs_hotkey_enable_background_press(false);
  }

  PropertiesDialog::~PropertiesDialog()
  {
    restoreHotkeyPress();
  }

  void PropertiesDialog::addPage(const char *nameKey, const std::function<QWidget *(QWidget *)> &createContent)
  {
    pageList->addItem(moduleText(nameKey));

    auto *scrollArea = new QScrollArea(pages);
    // Built inside the scroll area: moving a finished page into it makes Qt apply
    // the OBS theme to every widget again
    QWidget *content = createContent(scrollArea->viewport());
    scrollArea->setWidget(content);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    // Let the dialog's background show through, as it did before the scroll area
    scrollArea->viewport()->setAutoFillBackground(false);
    content->setAutoFillBackground(false);
    pages->addWidget(scrollArea);
  }

  void PropertiesDialog::restoreSize(int width, int height)
  {
    if (width <= 0 || height <= 0)
    {
      return;
    }

    // A size saved on a larger monitor still has to fit this one
    QSize size(std::max(width, kMinimumWidth), std::max(height, kMinimumHeight));
    if (QScreen *currentScreen = screen())
    {
      size = size.boundedTo(currentScreen->availableGeometry().size());
    }
    resize(size);
  }

  QSize PropertiesDialog::sizeToRemember() const
  {
    if (size() == QSize(kDefaultWidth, kDefaultHeight))
    {
      return QSize(0, 0);
    }
    return size();
  }

  QWidget *PropertiesDialog::createSaveButtonsPage(const std::vector<SaveButton> &buttons,
                                                 const std::vector<obs_key_combination_t> &hotkeys,
                                                 QWidget *parent)
  {
    auto *page = new QWidget(parent);

    buttonCountInput = new QSpinBox(page);
    buttonCountInput->setRange(1, static_cast<int>(Config::MAX_SAVE_BUTTON_COUNT));
    buttonCountInput->setValue(static_cast<int>(buttons.size()));
    buttonCountInput->setAlignment(Qt::AlignRight);
    // Sized to its digits so it doesn't stretch across the page on Windows and Linux
    buttonCountInput->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    QHBoxLayout *countLayout =
      createSettingRow("PropertiesButtonCount", "PropertiesButtonCountNote", buttonCountInput, page);
    removedButtonsNote = createMutedLabel(moduleText("PropertiesRemovedButtonsNote"), page);

    auto *grid = new QGridLayout();
    grid->setColumnStretch(2, 1);
    grid->setColumnStretch(3, 1);
    grid->addWidget(new QLabel(obs_module_text("PropertiesDuration"), page), 0, 1);
    grid->addWidget(new QLabel(obs_module_text("PropertiesLabel"), page), 0, 2);
    grid->addWidget(new QLabel(obs_module_text("PropertiesHotkey"), page), 0, 3);

    auto addHotkeyEdit = [&](size_t index, int row) {
      auto *hotkeyEdit = new HotkeyEdit(page);
      if (index < hotkeys.size())
      {
        hotkeyEdit->setCombination(hotkeys[index]);
      }
      grid->addWidget(hotkeyEdit, row, 3);
      hotkeyInputs.push_back(hotkeyEdit);

      auto *clearButton = new QPushButton(obs_module_text("PropertiesHotkeyClear"), page);
      connect(clearButton, &QPushButton::clicked, hotkeyEdit, &HotkeyEdit::clearCombination);
      grid->addWidget(clearButton, row, 4);
      return clearButton;
    };

    // Every slot gets a row; the button count shows or hides them
    for (size_t i = 0; i < Config::MAX_SAVE_BUTTON_COUNT; i++)
    {
      int row = static_cast<int>(i) + 1;
      bool inUse = i < buttons.size();
      SaveButton button = inUse ? buttons[i] : SaveButton{Config::SAVE_BUTTON_DEFAULTS[i], std::string()};

      QString nameText = QString::fromUtf8(obs_module_text("SaveClipButtonLabel")).arg(i + 1);
      auto *name = new QLabel(nameText, page);
      grid->addWidget(name, row, 0);

      auto *spinBox = new QSpinBox(page);
      spinBox->setRange(1, Config::MAX_BUFFER_LENGTH);
      spinBox->setSuffix(" sec");
      spinBox->setValue(button.seconds);
      grid->addWidget(spinBox, row, 1);

      // An empty label shows the default "Last ..." text as its placeholder
      auto *labelEdit = new QLineEdit(QString::fromStdString(button.label), page);
      labelEdit->setMaxLength(kMaxLabelLength);
      labelEdit->setPlaceholderText(formatDurationLabel(spinBox->value()));
      connect(spinBox, QOverload<int>::of(&QSpinBox::valueChanged), labelEdit,
              [labelEdit](int seconds) { labelEdit->setPlaceholderText(formatDurationLabel(seconds)); });
      grid->addWidget(labelEdit, row, 2);

      QPushButton *clear = addHotkeyEdit(i, row);
      buttonRows.push_back({name, spinBox, labelEdit, clear});
    }

    // Save Replay Buffer's hotkey is a setting row of its own: the field and its
    // Clear button side by side on the right
    auto *fullBufferHotkey = new HotkeyEdit(page);
    fullBufferHotkey->setMinimumWidth(200);
    if (FULL_BUFFER_HOTKEY < hotkeys.size())
    {
      fullBufferHotkey->setCombination(hotkeys[FULL_BUFFER_HOTKEY]);
    }
    hotkeyInputs.push_back(fullBufferHotkey);

    auto *fullBufferClear = new QPushButton(obs_module_text("PropertiesHotkeyClear"), page);
    connect(fullBufferClear, &QPushButton::clicked, fullBufferHotkey, &HotkeyEdit::clearCombination);

    auto *fullBufferInput = new QWidget(page);
    auto *fullBufferInputLayout = new QHBoxLayout(fullBufferInput);
    fullBufferInputLayout->setContentsMargins(0, 0, 0, 0);
    fullBufferInputLayout->addWidget(fullBufferHotkey);
    fullBufferInputLayout->addWidget(fullBufferClear);

    QHBoxLayout *fullBufferLayout = createSettingRow("PropertiesFullBufferHotkey", "PropertiesFullBufferHotkeyNote",
                                                     fullBufferInput, page);

    connect(buttonCountInput, QOverload<int>::of(&QSpinBox::valueChanged), this, &PropertiesDialog::showButtonRows);
    showButtonRows(buttonCountInput->value());

    auto *layout = new QVBoxLayout(page);
    layout->addLayout(countLayout);
    layout->addWidget(removedButtonsNote);
    layout->addSpacing(4);
    layout->addWidget(createDivider(page));
    layout->addSpacing(4);
    layout->addLayout(grid);
    layout->addWidget(createMutedLabel(moduleText("PropertiesHotkeyNote"), page));
    layout->addSpacing(4);
    layout->addWidget(createDivider(page));
    layout->addSpacing(4);
    layout->addLayout(fullBufferLayout);
    layout->addStretch();
    return page;
  }

  void PropertiesDialog::showButtonRows(int count)
  {
    for (size_t i = 0; i < buttonRows.size(); i++)
    {
      bool visible = static_cast<int>(i) < count;
      const ButtonRow &row = buttonRows[i];
      row.name->setVisible(visible);
      row.duration->setVisible(visible);
      row.label->setVisible(visible);
      hotkeyInputs[i]->setVisible(visible);
      row.clear->setVisible(visible);
    }
    removedButtonsNote->setVisible(count < static_cast<int>(properties.getButtons().size()));
  }

  QWidget *PropertiesDialog::createAboutPage(QWidget *parent)
  {
    auto *page = new QWidget(parent);

    auto *title = new QLabel(obs_module_text("ReplayBufferPro"), page);
    title->setProperty("class", "text-large"); // OBS theme class

    auto *version = new QLabel(QString::fromUtf8(obs_module_text("PropertiesAboutVersion")).arg(PLUGIN_VERSION), page);

    updateButton = new QPushButton(moduleText("PropertiesAboutCheckUpdates"), page);
    updateStatusLabel = new QLabel(page);
    updateStatusLabel->setTextFormat(Qt::RichText);
    updateStatusLabel->setWordWrap(true); // curl's error text can be long
    updateStatusLabel->setOpenExternalLinks(true);
    updateCommandRow = createUpdateCommandRow(page);
    updateChecker = new UpdateChecker(this);
    updateInstaller = new UpdateInstaller(this);
    connect(updateButton, &QPushButton::clicked, this, [this]() {
      availableUpdate.package.isValid() ? installUpdate() : checkForUpdates();
    });
    connect(updateChecker, &UpdateChecker::finished, this, &PropertiesDialog::showUpdateResult);
    connect(updateInstaller, &UpdateInstaller::finished, this, &PropertiesDialog::showInstallResult);
    connect(updateInstaller, &UpdateInstaller::progressChanged, this, [this](int percent) {
      showUpdateStatus(percent < 100 ? moduleText("PropertiesAboutDownloading").arg(percent)
                                     : moduleText("PropertiesAboutInstalling"));
    });
    if (!UpdateInstaller::pendingVersion().isEmpty())
    {
      updateButton->setEnabled(false);
      showUpdateStatus(moduleText("PropertiesAboutUpdated").arg(UpdateInstaller::pendingVersion()));
    }

    auto *starButton = new QPushButton(obs_module_text("PropertiesAboutStar"), page);
    connect(starButton, &QPushButton::clicked, this, []() { QDesktopServices::openUrl(QUrl(kRepoUrl)); });

    auto *actions = new QGridLayout();
    actions->setHorizontalSpacing(14);
    actions->setColumnStretch(1, 1);
    actions->addWidget(updateButton, 0, 0);
    actions->addWidget(updateStatusLabel, 0, 1);
    actions->addWidget(updateCommandRow, 1, 0, 1, 2);
    actions->addWidget(starButton, 2, 0);
    actions->addWidget(createMutedLabel(moduleText("PropertiesAboutStarNote"), page), 2, 1);

    QStringList links = {
      link(kUsageUrl, "PropertiesAboutUsage"),
      link(kChangelogUrl, "PropertiesAboutChangelog"),
      link(kWebsiteUrl, "PropertiesAboutWebsite"),
      link(kIssuesUrl, "PropertiesAboutIssues"),
    };
    auto *linkLabel = new QLabel(links.join("<br>"), page);
    linkLabel->setTextFormat(Qt::RichText);
    linkLabel->setOpenExternalLinks(true);

    auto *layout = new QVBoxLayout(page);
    layout->addWidget(title);
    layout->addWidget(version);
    layout->addSpacing(4);
    layout->addLayout(actions);
    layout->addSpacing(8);
    layout->addWidget(linkLabel);
    layout->addSpacing(8);
    layout->addWidget(createMutedLabel(moduleText("PropertiesAboutLogTip"), page));
    layout->addStretch();
    return page;
  }

  QWidget *PropertiesDialog::createUpdateCommandRow(QWidget *parent)
  {
    auto *row = new QWidget(parent);
    updateCommandInput = new QLineEdit(row);
    updateCommandInput->setReadOnly(true);
    updateCommandInput->setAccessibleName(moduleText("PropertiesAboutCommand"));
    auto *copyButton = new QPushButton(moduleText("PropertiesAboutCopy"), row);
    connect(copyButton, &QPushButton::clicked, this, [this, copyButton]() {
      QGuiApplication::clipboard()->setText(updateCommandInput->text());
      copyButton->setText(moduleText("PropertiesAboutCopied"));
    });

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(updateCommandInput, 1);
    layout->addWidget(copyButton);
    row->hide();
    return row;
  }

  void PropertiesDialog::showUpdateStatus(const QString &text, const QString &richSuffix)
  {
    updateStatusLabel->setText(text.toHtmlEscaped() + (richSuffix.isEmpty() ? "" : " " + richSuffix));
  }

  void PropertiesDialog::checkForUpdates()
  {
    updateButton->setEnabled(false);
    showUpdateStatus(moduleText("PropertiesAboutChecking"));
    updateChecker->check();
  }

  void PropertiesDialog::showUpdateResult(const UpdateChecker::Result &result)
  {
    updateButton->setEnabled(true);
    updateCommandRow->hide();
    switch (result.status)
    {
    case UpdateChecker::Result::Status::UpToDate:
      showUpdateStatus(moduleText("PropertiesAboutUpToDate"));
      break;
    case UpdateChecker::Result::Status::UpdateAvailable:
      if (!result.requiredObs.isEmpty())
      {
        showUpdateStatus(moduleText("PropertiesAboutNeedsObs").arg(result.latestVersion, result.requiredObs));
      }
      else if (!result.package.isValid())
      {
        showUpdateStatus(moduleText("PropertiesAboutUpdateAvailable").arg(result.latestVersion),
                         link(kLatestReleaseUrl, "PropertiesAboutDownloadUpdate"));
      }
      else if (!result.installation.updatesInPlace())
      {
        showUpdateStatus(moduleText("PropertiesAboutRunCommand").arg(result.latestVersion),
                         link(kLatestReleaseUrl, "PropertiesAboutWhatsNew"));
        updateCommandInput->setText(result.package.command(result.installation.kind));
        updateCommandInput->setCursorPosition(0);
        updateCommandRow->show();
      }
      else
      {
        availableUpdate = result;
        updateButton->setText(moduleText("PropertiesAboutUpdateNow").arg(result.latestVersion));
        showUpdateStatus(moduleText("PropertiesAboutUpdateAvailable").arg(result.latestVersion),
                         link(kLatestReleaseUrl, "PropertiesAboutWhatsNew"));
      }
      break;
    case UpdateChecker::Result::Status::Failed:
      showUpdateStatus(moduleText("PropertiesAboutCheckFailed").arg(result.error));
      break;
    }
  }

  void PropertiesDialog::installUpdate()
  {
    updateButton->setEnabled(false);
    showUpdateStatus(moduleText("PropertiesAboutDownloading").arg(0));
    updateInstaller->install(availableUpdate.latestVersion, availableUpdate.package, availableUpdate.installation);
  }

  void PropertiesDialog::showInstallResult(const QString &error)
  {
    if (error.isEmpty())
    {
      showUpdateStatus(moduleText("PropertiesAboutUpdated").arg(availableUpdate.latestVersion));
      return; // The button stays off until OBS restarts
    }
    availableUpdate = {};
    updateButton->setText(moduleText("PropertiesAboutCheckUpdates"));
    updateButton->setEnabled(true);
    showUpdateStatus(moduleText("PropertiesAboutUpdateFailed").arg(error, PLUGIN_VERSION),
                     link(kLatestReleaseUrl, "PropertiesAboutDownloadUpdate"));
  }

  std::vector<SaveButton> PropertiesDialog::buttons() const
  {
    std::vector<SaveButton> values;
    int count = buttonCountInput->value();
    for (int i = 0; i < count; i++)
    {
      const ButtonRow &row = buttonRows[static_cast<size_t>(i)];
      values.push_back({row.duration->value(), row.label->text().trimmed().toStdString()});
    }
    return values;
  }

  bool PropertiesDialog::inMemoryClips() const { return saveMethodPage->inMemoryClips(); }
  bool PropertiesDialog::customFilenames() const { return filenamesPage->customFilenames(); }
  std::string PropertiesDialog::filenameTemplate() const { return filenamesPage->filenameTemplate(); }
  std::string PropertiesDialog::titleFallback() const { return filenamesPage->titleFallback(); }
  ClipTarget PropertiesDialog::clipTarget() const { return instantReplayPage->clipTarget(); }

  std::vector<size_t> PropertiesDialog::changedHotkeys() const
  {
    std::vector<size_t> changed;
    size_t count = static_cast<size_t>(buttonCountInput->value());
    for (size_t i = 0; i < hotkeyInputs.size(); i++)
    {
      bool inUse = i < count || i == FULL_BUFFER_HOTKEY;
      if (inUse && hotkeyInputs[i]->isChanged())
      {
        changed.push_back(i);
      }
    }
    return changed;
  }

  obs_key_combination_t PropertiesDialog::hotkey(size_t index) const
  {
    return hotkeyInputs[index]->combination();
  }

  bool PropertiesDialog::hasChanges() const
  {
    const std::vector<SaveButton> current = buttons();
    const std::vector<SaveButton> &stored = properties.getButtons();
    const bool sameButtons =
      std::equal(current.begin(), current.end(), stored.begin(), stored.end(),
                 [](const SaveButton &a, const SaveButton &b) { return a.seconds == b.seconds && a.label == b.label; });
    return !sameButtons || !changedHotkeys().empty() || inMemoryClips() != properties.getInMemoryClips() ||
           customFilenames() != properties.getCustomFilenames() ||
           filenameTemplate() != properties.getFilenameTemplate() ||
           titleFallback() != properties.getTitleFallback() || clipTarget().uuid != appliedClipTarget.uuid;
  }

  void PropertiesDialog::updateApplyButton()
  {
    applyButton->setEnabled(hasChanges());
  }

  void PropertiesDialog::apply()
  {
    filenamesPage->fillDefaults();

    // Only the hotkeys just applied; an edit on a hidden row stays pending
    // until its row is shown and applied
    std::vector<size_t> applying = changedHotkeys();
    emit applied();
    for (size_t index : applying)
    {
      hotkeyInputs[index]->markApplied();
    }
    appliedClipTarget = clipTarget();
    showButtonRows(buttonCountInput->value());
    updateApplyButton();
  }

} // namespace ReplayBufferPro
