/**
 * @file properties-dialog.hpp
 * @brief Replay Buffer Pro properties window
 * @author Joshua Potter
 * @copyright GPL v2 or later
 *
 * Every plugin option lives on a page of this window. New options get a page
 * (or a row on an existing one) here rather than a dialog of their own.
 */

#pragma once

// OBS includes
#include <obs.h>

// Qt includes
#include <QDialog>
#include <QSize>

// STL includes
#include <functional>
#include <vector>

// Local includes
#include "config/config.hpp"
#include "managers/plugin-properties.hpp"
#include "utils/update-checker.hpp"
#include "utils/update-installer.hpp"

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QWidget;

namespace ReplayBufferPro
{
  class FilenamesPage;
  class HotkeyEdit;
  class InstantReplayPage;
  class SaveMethodPage;

  /**
   * @brief Properties window with a page list on the left, styled after OBS Settings
   *
   * OK and Apply emit applied(); the owner reads the getters and stores the
   * values. Cancel closes without applying anything since the last Apply.
   * Apply is available only while something differs from what is stored.
   * OBS's background hotkeys are paused while the window is open, as OBS
   * does for its own Settings window, so pressing a bound key to rebind it
   * does not save a clip.
   */
  class PropertiesDialog : public QDialog
  {
    Q_OBJECT

  public:
    enum class Page
    {
      SaveButtons,
      SaveMethod,
      Filenames,
      InstantReplay,
      About
    };

    /**
     * @brief Hotkey index of the Save Replay Buffer row, OBS's own Save Replay hotkey
     *        (same as HotkeyManager::FULL_BUFFER)
     */
    static constexpr size_t FULL_BUFFER_HOTKEY = Config::MAX_SAVE_BUTTON_COUNT;

    /**
     * @param properties What the window edits; must hold the values the window had when
     *                   applied() returns, and outlive the window
     * @param hotkeys Current hotkey of every save button slot, then OBS's Save Replay hotkey
     *                (MAX_SAVE_BUTTON_COUNT + 1 entries; an empty combination if unbound)
     * @param page Page to open on
     * @param parent Parent widget
     */
    PropertiesDialog(const PluginProperties &properties, const std::vector<obs_key_combination_t> &hotkeys,
                     Page page, QWidget *parent = nullptr);
    ~PropertiesDialog() override;

    /**
     * @brief The save buttons in use, with their durations and labels
     */
    std::vector<SaveButton> buttons() const;
    bool inMemoryClips() const;
    bool customFilenames() const;
    std::string filenameTemplate() const;
    std::string titleFallback() const;
    ClipTarget clipTarget() const;

    /**
     * @brief Hotkeys the user picked or cleared since the last Apply, for buttons in use
     *        and FULL_BUFFER_HOTKEY
     */
    std::vector<size_t> changedHotkeys() const;

    /**
     * @brief Hotkey shown for a save button or FULL_BUFFER_HOTKEY (an empty combination when cleared)
     */
    obs_key_combination_t hotkey(size_t index) const;

    /**
     * @brief Opens at a size the user chose before, kept within the minimum
     *        and the screen; zero means the default size
     */
    void restoreSize(int width, int height);

    /**
     * @brief The window's size if the user changed it from the default, else 0 x 0
     */
    QSize sizeToRemember() const;

  signals:
    void applied();

  private:
    /**
     * @brief Widgets of one save button row, shown while its slot is in use
     */
    struct ButtonRow
    {
      QLabel *name;
      QSpinBox *duration;
      QLineEdit *label;
      QPushButton *clear;
    };

    const PluginProperties &properties;
    QListWidget *pageList;
    QStackedWidget *pages;
    QPushButton *applyButton;
    QSpinBox *buttonCountInput;
    QLabel *removedButtonsNote; ///< Shown once the user removes buttons
    std::vector<ButtonRow> buttonRows;
    std::vector<HotkeyEdit *> hotkeyInputs; ///< One per slot, then Save Replay Buffer
    SaveMethodPage *saveMethodPage;
    FilenamesPage *filenamesPage;
    InstantReplayPage *instantReplayPage;
    ClipTarget appliedClipTarget; ///< As the page shows it: a source found by name has another UUID stored
    QPushButton *updateButton; ///< Checks for updates, then installs the one it found
    QLabel *updateStatusLabel;
    QWidget *updateCommandRow; ///< Linux: the command that updates the plugin, shown once there is one
    QLineEdit *updateCommandInput;
    UpdateChecker *updateChecker;
    UpdateInstaller *updateInstaller;
    UpdateChecker::Result availableUpdate; ///< What the button installs, while its package is valid

    QWidget *createSaveButtonsPage(const std::vector<SaveButton> &buttons,
                                   const std::vector<obs_key_combination_t> &hotkeys, QWidget *parent);
    QWidget *createAboutPage(QWidget *parent);
    void showButtonRows(int count);
    QWidget *createUpdateCommandRow(QWidget *parent);
    void checkForUpdates();
    void installUpdate();
    void showUpdateResult(const UpdateChecker::Result &result);
    void showInstallResult(const QString &error);
    void showUpdateStatus(const QString &text, const QString &richSuffix = {});

    /**
     * @brief Whether the window holds anything that isn't stored yet
     */
    bool hasChanges() const;
    void updateApplyButton();

    /**
     * @brief Adds a page to the list and the stack, wrapped in a scroll area that scrolls only when the
     *        window is shorter than the page
     * @param createContent Creates the page as a child of the widget it is given
     */
    void addPage(const char *nameKey, const std::function<QWidget *(QWidget *)> &createContent);

    void apply();
  };

} // namespace ReplayBufferPro
