/**
 * @file update-dialog.cpp
 * @brief Implementation of the new version dialog
 */

#include "ui/update-dialog.hpp"
#include "ui/new-version-section.hpp"
#include "ui/setting-widgets.hpp"

// Qt includes
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr int kWidth = 640;
    constexpr int kHeight = 440;
    constexpr int kHeightWithoutChanges = 160;
  } // namespace

  UpdateDialog::UpdateDialog(const UpdateChecker::Result &result, QWidget *parent) : QDialog(parent)
  {
    setWindowTitle(moduleText("UpdateDialogTitle"));
    resize(kWidth, result.changes.empty() ? kHeightWithoutChanges : kHeight);

    auto *scrollArea = new QScrollArea(this);
    auto *page = new QWidget(scrollArea->viewport());
    auto *newVersion = new NewVersionSection(page);
    newVersion->hideTopDivider();
    newVersion->showAvailable(result);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->addWidget(newVersion);
    pageLayout->addStretch();
    scrollArea->setWidget(page);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->viewport()->setAutoFillBackground(false); // Shows the dialog's own background
    page->setAutoFillBackground(false);

    auto *hideButton = new QPushButton(moduleText("UpdateDialogHide"), this);
    hideButton->setAutoDefault(false);
    auto *closeButton = new QPushButton(moduleText("UpdateDialogNotNow"), this);
    closeButton->setDefault(true); // Enter never installs or hides anything
    connect(hideButton, &QPushButton::clicked, this, [this]() {
      emit hideVersion();
      close();
    });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);
    connect(newVersion, &NewVersionSection::installStarted, this, [hideButton, closeButton]() {
      hideButton->setEnabled(false);
      closeButton->setText(moduleText("UpdateDialogCancel")); // Closing stops the download
    });
    connect(newVersion, &NewVersionSection::installFinished, this, [hideButton, closeButton](bool installed) {
      hideButton->setEnabled(true);
      hideButton->setVisible(!installed);
      closeButton->setText(moduleText(installed ? "UpdateDialogClose" : "UpdateDialogNotNow"));
    });

    auto *buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(hideButton);
    buttons->addWidget(closeButton);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(scrollArea, 1);
    layout->addLayout(buttons);
    closeButton->setFocus();
  }
} // namespace ReplayBufferPro
