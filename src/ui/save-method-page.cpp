/**
 * @file save-method-page.cpp
 * @brief Implementation of the Save Method page
 */

#include "ui/save-method-page.hpp"
#include "ui/setting-widgets.hpp"
#include "managers/replay-buffer-manager.hpp"

// Qt includes
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  SaveMethodPage::SaveMethodPage(bool inMemoryClips, QWidget *parent) : QWidget(parent)
  {
    throughObsOption = createRadioButton("SaveMethodObs", this);
    fromMemoryOption = createRadioButton("InMemoryClips", this);
    (inMemoryClips ? fromMemoryOption : throughObsOption)->setChecked(true);

    supportNotice = new Notice(this);

    memoryDetails = new QWidget(this);
    auto *detailsLayout = new QVBoxLayout(memoryDetails);
    detailsLayout->setContentsMargins(0, 0, 0, 0);
    detailsLayout->setSpacing(6);
    detailsLayout->addWidget(new QLabel(moduleText("SaveMethodGoodToKnow"), memoryDetails));
    for (const char *key : {"SaveMethodNoFallback", "SaveMethodNoEvent", "SaveMethodFullBuffer"})
    {
      detailsLayout->addWidget(createMutedLabel(QString::fromUtf8("•  ") + moduleText(key), memoryDetails));
    }

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(createOption(throughObsOption, "SaveMethodObsNote", this));
    layout->addSpacing(8);
    layout->addLayout(createOption(fromMemoryOption, "InMemoryClipsNote", this));
    layout->addSpacing(8);
    layout->addWidget(supportNotice);
    layout->addSpacing(8);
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
    if (!inMemoryClips())
    {
      supportNotice->setMessage(Notice::Tone::Info, QString());
      return;
    }

    switch (ReplayBufferManager::memorySupport())
    {
    case ReplayBufferManager::MemorySupport::Supported:
      supportNotice->setMessage(Notice::Tone::Success, moduleText("SaveMethodSupported"));
      break;
    case ReplayBufferManager::MemorySupport::Unsupported:
      supportNotice->setMessage(Notice::Tone::Warning, moduleText("SaveMethodUnsupported"));
      break;
    case ReplayBufferManager::MemorySupport::Unknown:
      supportNotice->setMessage(Notice::Tone::Info, moduleText("SaveMethodUnknown"));
      break;
    }
  }
} // namespace ReplayBufferPro
