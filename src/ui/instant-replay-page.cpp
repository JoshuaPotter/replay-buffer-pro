/**
 * @file instant-replay-page.cpp
 * @brief Implementation of the Instant Replay page
 */

#include "ui/instant-replay-page.hpp"
#include "ui/setting-widgets.hpp"
#include "managers/clip-loader.hpp"

// Qt includes
#include <QComboBox>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// STL includes
#include <algorithm>

namespace ReplayBufferPro
{
  InstantReplayPage::InstantReplayPage(const ClipTarget &clipTarget, bool loadWhileLive, QWidget *parent)
      : QWidget(parent)
  {
    targetInput = new QComboBox(this);
    targetInput->setFixedWidth(220);
    fillTargets(clipTarget);

    missingNotice = new Notice(this);
    setupSteps = createSetupSteps();
    liveOptions = createLiveOptions(loadWhileLive);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(createSettingRow("ClipTarget", "ClipTargetNote", targetInput, this));
    layout->addWidget(missingNotice);
    layout->addSpacing(4);
    layout->addWidget(createDivider(this));
    layout->addSpacing(4);
    layout->addWidget(setupSteps);
    layout->addWidget(liveOptions);
    layout->addStretch();

    connect(targetInput, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
      refresh();
      emit changed();
    });
    connect(replaceOption, &QRadioButton::toggled, this, &InstantReplayPage::changed);
    refresh();
  }

  void InstantReplayPage::fillTargets(const ClipTarget &clipTarget)
  {
    auto add = [this](const ClipTarget &target, const QString &text) {
      targets.push_back(target);
      targetInput->addItem(text);
    };

    add({}, moduleText("ClipTargetNone"));
    for (const ClipTarget &source : ClipLoader::mediaSources())
    {
      add(source, QString::fromStdString(source.name));
    }
    if (clipTarget.isEmpty())
    {
      if (targets.size() == 1)
      {
        targetInput->setItemText(0, moduleText("ClipTargetNoSources"));
      }
      return;
    }

    OBSSourceAutoRelease current = ClipLoader::find(clipTarget);
    const std::string uuid = current ? obs_source_get_uuid(current) : std::string();
    auto match = std::find_if(targets.begin() + 1, targets.end(),
                              [&](const ClipTarget &target) { return target.uuid == uuid; });
    if (match == targets.end())
    {
      // Kept, so applying other changes from another scene collection doesn't turn it off
      add(clipTarget, QString::fromStdString(clipTarget.name));
      missingIndex = targetInput->count() - 1;
      targetInput->setCurrentIndex(missingIndex);
      return;
    }
    targetInput->setCurrentIndex(static_cast<int>(match - targets.begin()));
  }

  QWidget *InstantReplayPage::createSetupSteps()
  {
    auto *content = new QWidget(this);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(new QLabel(moduleText("ClipTargetSetup"), content));
    int number = 1;
    for (const char *key : {"ClipTargetStepAdd", "ClipTargetStepChoose", "ClipTargetStepSave"})
    {
      layout->addWidget(createMutedLabel(QString("%1.  %2").arg(number++).arg(moduleText(key)), content));
    }
    return content;
  }

  QWidget *InstantReplayPage::createLiveOptions(bool loadWhileLive)
  {
    auto *content = new QWidget(this);
    waitOption = createRadioButton("LoadWhileLiveWait", content);
    replaceOption = createRadioButton("LoadWhileLiveReplace", content);
    (loadWhileLive ? replaceOption : waitOption)->setChecked(true);

    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(moduleText("LoadWhileLive"), content));
    layout->addLayout(createOption(waitOption, "LoadWhileLiveWaitNote", content));
    layout->addSpacing(8);
    layout->addLayout(createOption(replaceOption, "LoadWhileLiveReplaceNote", content));
    layout->addSpacing(8);
    layout->addWidget(createMutedLabel(moduleText("ClipTargetFullBuffer"), content));
    return content;
  }

  ClipTarget InstantReplayPage::clipTarget() const
  {
    return targets[static_cast<size_t>(targetInput->currentIndex())];
  }

  bool InstantReplayPage::loadWhileLive() const { return replaceOption->isChecked(); }

  InstantReplayPage::State InstantReplayPage::state() const
  {
    if (targets.size() == 1)
    {
      return State::NoSources;
    }
    const int index = targetInput->currentIndex();
    return index == 0 ? State::Off : index == missingIndex ? State::Missing : State::Ready;
  }

  void InstantReplayPage::refresh()
  {
    const State current = state();
    const bool chosen = current == State::Ready || current == State::Missing;
    targetInput->setEnabled(current != State::NoSources);
    setupSteps->setVisible(!chosen);
    liveOptions->setVisible(chosen);
    missingNotice->setMessage(Notice::Tone::Warning, current == State::Missing
                                                       ? moduleText("ClipTargetMissing").arg(targetInput->currentText())
                                                       : QString());
  }
} // namespace ReplayBufferPro
