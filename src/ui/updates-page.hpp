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

class QCheckBox;
class QPushButton;

namespace ReplayBufferPro
{
  class ThemedLabel;
  class NewVersionSection;

  /**
   * @brief Checks for updates and installs them when asked, and holds the
   *        option to check each time OBS starts
   */
  class UpdatesPage : public QWidget
  {
    Q_OBJECT

  public:
    explicit UpdatesPage(bool checkAtStartup, QWidget *parent = nullptr);

    bool checkAtStartup() const;

  signals:
    void changed();

  private:
    QCheckBox *startupInput;
    QPushButton *checkButton;
    ThemedLabel *checkStatus;      ///< Up to date, or why the check failed
    NewVersionSection *newVersion; ///< The new version, once there is one
    UpdateChecker *checker;

    void check();
    void showCheckResult(const UpdateChecker::Result &result);
  };
} // namespace ReplayBufferPro
