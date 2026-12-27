/**
 * @file instant-replay-page.hpp
 * @brief Properties page for showing finished clips in OBS
 */

#pragma once

// Qt includes
#include <QWidget>

// STL includes
#include <vector>

// Local includes
#include "managers/plugin-properties.hpp"

class QComboBox;
class QRadioButton;

namespace ReplayBufferPro
{
  class Notice;

  /**
   * @brief Chooses the media source finished clips load into, and what happens while it is live
   */
  class InstantReplayPage : public QWidget
  {
    Q_OBJECT

  public:
    InstantReplayPage(const ClipTarget &clipTarget, bool loadWhileLive, QWidget *parent = nullptr);

    ClipTarget clipTarget() const;
    bool loadWhileLive() const;

  signals:
    void changed();

  private:
    /**
     * @brief How far the user has got; decides what the page shows
     */
    enum class State
    {
      NoSources, ///< Nothing to choose: how to add a media source
      Off,       ///< Sources exist, none chosen: how to set it up
      Ready,     ///< A source is chosen: what happens while it is live
      Missing    ///< The chosen source is in another scene collection: a warning, plus Ready's choice
    };

    QComboBox *targetInput;
    std::vector<ClipTarget> targets; ///< One per item of targetInput; the first is empty
    int missingIndex = -1;           ///< Item of a source that isn't in this scene collection
    Notice *missingNotice;
    QWidget *setupSteps;
    QWidget *liveOptions;
    QRadioButton *waitOption;
    QRadioButton *replaceOption;

    void fillTargets(const ClipTarget &clipTarget);
    QWidget *createSetupSteps();
    QWidget *createLiveOptions(bool loadWhileLive);
    State state() const;
    void refresh();
  };
} // namespace ReplayBufferPro
