/**
 * @file startup-update-check.hpp
 * @brief The opt-in update check each time OBS starts
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QObject>
#include <QPointer>
#include <QTimer>

// Local includes
#include "utils/update-checker.hpp"

namespace ReplayBufferPro
{
  class PluginProperties;
  class UpdateDialog;

  /**
   * @brief Checks once after OBS has loaded, if the user turned that on, and
   *        shows a dialog when there is a version the user hasn't hidden
   *
   * The dialog doesn't block OBS. It waits for any open modal window and for
   * streaming and recording to end, so it never appears in either. A failed
   * check is only logged.
   */
  class StartupUpdateCheck : public QObject
  {
    Q_OBJECT

  public:
    /**
     * @param properties Must outlive this object or its stop() call
     */
    explicit StartupUpdateCheck(PluginProperties &properties, QObject *parent = nullptr);

    /**
     * @brief Makes no request unless the option is on
     */
    void start();

    /**
     * @brief Ends a check or download in flight and closes the dialog
     */
    void stop();

  private:
    PluginProperties &properties;
    UpdateChecker *checker = nullptr;
    QTimer showTimer; ///< Tries again while the dialog would be in the way
    UpdateChecker::Result available;
    QPointer<UpdateDialog> dialog;

    void handleResult(const UpdateChecker::Result &result);
    void showDialog();
    void hideVersion();
  };
} // namespace ReplayBufferPro
