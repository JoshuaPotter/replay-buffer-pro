/**
 * @file updates-page.hpp
 * @brief The properties window's Updates page
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QWidget>

// Local includes
#include "utils/update-checker.hpp"
#include "utils/update-installer.hpp"

class QPushButton;

namespace ReplayBufferPro
{
  class ThemedLabel;
  class NewVersionSection;

  /**
   * @brief Checks for updates and installs them, only when asked
   */
  class UpdatesPage : public QWidget
  {
    Q_OBJECT

  public:
    explicit UpdatesPage(QWidget *parent = nullptr);

  private:
    QPushButton *checkButton;
    ThemedLabel *checkStatus;      ///< Up to date, or why the check failed
    NewVersionSection *newVersion; ///< The new version, once there is one
    UpdateChecker *checker;
    UpdateInstaller *installer;
    UpdateChecker::Result available; ///< What the Update button installs

    void check();
    void showCheckResult(const UpdateChecker::Result &result);
    void install();
    void showInstallResult(const QString &error);
  };
} // namespace ReplayBufferPro
