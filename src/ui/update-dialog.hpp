/**
 * @file update-dialog.hpp
 * @brief Tells the user about a new version after OBS starts
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QDialog>

// Local includes
#include "utils/update-checker.hpp"

namespace ReplayBufferPro
{
  /**
   * @brief A new version, what changed and the way to get it
   *
   * Closing it hides it until the next OBS start. hideVersion() asks for it to
   * stay hidden until a newer version is out.
   */
  class UpdateDialog : public QDialog
  {
    Q_OBJECT

  public:
    explicit UpdateDialog(const UpdateChecker::Result &result, QWidget *parent = nullptr);

  signals:
    void hideVersion();
  };
} // namespace ReplayBufferPro
