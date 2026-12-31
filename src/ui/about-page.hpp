/**
 * @file about-page.hpp
 * @brief The properties window's About page: version, updates and links
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QWidget>

// Local includes
#include "utils/update-checker.hpp"
#include "utils/update-installer.hpp"

class QLineEdit;
class QPushButton;

namespace ReplayBufferPro
{
  class Notice;

  /**
   * @brief Shows the version and links, and checks for and installs updates when asked
   *
   * One button checks. What it finds appears in a notice below, with an Update
   * button of its own when this installation can be updated in place, or the
   * command to run on Linux.
   */
  class AboutPage : public QWidget
  {
    Q_OBJECT

  public:
    explicit AboutPage(QWidget *parent = nullptr);

  private:
    QPushButton *checkButton;
    Notice *updateNotice;       ///< The result of a check or an install
    QWidget *commandRow;        ///< Linux: the command that installs the update
    QLineEdit *commandInput;
    UpdateChecker *checker;
    UpdateInstaller *installer;
    UpdateChecker::Result available; ///< What the Update button installs

    QWidget *createCommandRow();
    void check();
    void showCheckResult(const UpdateChecker::Result &result);
    void install();
    void showInstallResult(const QString &error);
    void showRestartNotice(const QString &version);
  };
} // namespace ReplayBufferPro
