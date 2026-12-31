/**
 * @file new-version-section.hpp
 * @brief The Updates page's section for a new version
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QString>
#include <QWidget>

// Local includes
#include "utils/update-checker.hpp"

class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QVBoxLayout;

namespace ReplayBufferPro
{
  class ThemedLabel;

  /**
   * @brief A new version: what changed, and the way this installation gets it
   *
   * That is an Update button, a command to copy (Linux) or a download link.
   */
  class NewVersionSection : public QWidget
  {
    Q_OBJECT

  public:
    explicit NewVersionSection(QWidget *parent = nullptr);

    void showAvailable(const UpdateChecker::Result &result);
    void showProgress(int percent);
    void showFailed(const QString &error);
    /**
     * @brief The new version is in place and OBS has to restart
     */
    void showInstalled(const QString &version);

  signals:
    void updateClicked();

  private:
    QString version;
    QLabel *title;
    ThemedLabel *status; ///< One line on what happens next
    QPushButton *updateButton;
    QProgressBar *progress;
    QWidget *commandRow;
    QLineEdit *commandInput;
    QPushButton *copyButton;
    QWidget *changes; ///< What's new; hidden when the changelog couldn't be read
    QVBoxLayout *changesList;

    QWidget *createCommandRow();
    QWidget *createChanges();
    void setStatus(const QString &text, const char *themeClass = "text-muted", const QString &link = {});
    void setChanges(const std::vector<ChangelogEntry> &entries);
  };
} // namespace ReplayBufferPro
