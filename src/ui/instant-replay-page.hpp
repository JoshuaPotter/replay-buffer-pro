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

namespace ReplayBufferPro
{
  class ThemedLabel;

  /**
   * @brief Chooses the media source finished clips load into
   */
  class InstantReplayPage : public QWidget
  {
    Q_OBJECT

  public:
    InstantReplayPage(const ClipTarget &clipTarget, QWidget *parent = nullptr);

    ClipTarget clipTarget() const;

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
      Ready,     ///< A source is chosen: what loading does to it
      Missing    ///< The chosen source is in another scene collection: a warning, plus Ready's details
    };

    QComboBox *targetInput;
    std::vector<ClipTarget> targets; ///< One per item of targetInput; the first is empty
    int missingIndex = -1;           ///< Item of a source that isn't in this scene collection
    ThemedLabel *targetNote; ///< What the setting does, or that its source is missing
    QWidget *setupSteps;
    QWidget *details;

    void fillTargets(const ClipTarget &clipTarget);
    QWidget *createSetupSteps();
    State state() const;
    void refresh();
  };
} // namespace ReplayBufferPro
