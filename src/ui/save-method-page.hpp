/**
 * @file save-method-page.hpp
 * @brief Properties page for how clips get to the disk
 */

#pragma once

// Qt includes
#include <QWidget>

class QRadioButton;

namespace ReplayBufferPro
{
  class ThemedLabel;

  /**
   * @brief Chooses between saving through OBS and straight from memory
   *
   * A line under it says what choosing memory means for the current recording
   * settings, and is hidden while clips save through OBS.
   */
  class SaveMethodPage : public QWidget
  {
    Q_OBJECT

  public:
    explicit SaveMethodPage(bool inMemoryClips, QWidget *parent = nullptr);

    bool inMemoryClips() const;

  signals:
    void changed();

  private:
    QRadioButton *throughObsOption;
    QRadioButton *fromMemoryOption;
    ThemedLabel *supportStatus;
    QWidget *memoryDetails;

    void refresh();
  };
} // namespace ReplayBufferPro
