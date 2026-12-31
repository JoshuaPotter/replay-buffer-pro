/**
 * @file save-method-page.cpp
 * @brief Implementation of the Save Method page
 */

#include "ui/save-method-page.hpp"
#include "ui/setting-widgets.hpp"
#include "managers/replay-buffer-manager.hpp"

// Qt includes
#include <QRadioButton>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  SaveMethodPage::SaveMethodPage(bool inMemoryClips, QWidget *parent) : QWidget(parent)
  {
    throughObsOption = createRadioButton("SaveMethodObs", this);
    fromMemoryOption = createRadioButton("InMemoryClips", this);
    (inMemoryClips ? fromMemoryOption : throughObsOption)->setChecked(true);

    supportStatus = createMutedLabel({}, this);

    memoryDetails = new QWidget(this);
    auto *detailsLayout = new QVBoxLayout(memoryDetails);
    detailsLayout->setContentsMargins(0, 0, 0, 0);
    detailsLayout->setSpacing(12);
    detailsLayout->addWidget(createDivider(memoryDetails));
    detailsLayout->addWidget(createDetailList("SaveMethodGoodToKnow",
                                              {"SaveMethodNoFallback", "SaveMethodNoEvent", "SaveMethodFullBuffer"},
                                              memoryDetails));

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(createOption(throughObsOption, "SaveMethodObsNote", this));
    layout->addSpacing(8);
    layout->addLayout(createOption(fromMemoryOption, "InMemoryClipsNote", this, supportStatus));
    layout->addSpacing(4);
    layout->addWidget(memoryDetails);
    layout->addStretch();

    connect(fromMemoryOption, &QRadioButton::toggled, this, [this]() {
      refresh();
      emit changed();
    });
    refresh();
  }

  bool SaveMethodPage::inMemoryClips() const { return fromMemoryOption->isChecked(); }

  void SaveMethodPage::refresh()
  {
    memoryDetails->setVisible(inMemoryClips());
    supportStatus->setVisible(inMemoryClips());
    if (!inMemoryClips())
    {
      return;
    }

    switch (ReplayBufferManager::memorySupport())
    {
    case ReplayBufferManager::MemorySupport::Supported:
      supportStatus->setMessage(moduleText("SaveMethodSupported"), "text-success");
      break;
    case ReplayBufferManager::MemorySupport::Unsupported:
      supportStatus->setMessage(moduleText("SaveMethodUnsupported"), "text-warning");
      break;
    case ReplayBufferManager::MemorySupport::Unknown:
      supportStatus->setMessage(moduleText("SaveMethodUnknown"));
      break;
    }
  }
} // namespace ReplayBufferPro
