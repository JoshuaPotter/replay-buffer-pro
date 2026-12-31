/**
 * @file setting-widgets.cpp
 * @brief Implementation of the properties window's shared building blocks
 */

#include "ui/setting-widgets.hpp"

// OBS includes
#include <obs-module.h>

// Qt includes
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QStyle>
#include <QVBoxLayout>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr int kOptionIndent = 21; // Lines a description up with its button's text

    // Palette roles, so each OBS theme supplies its own colors
    constexpr const char *kRadioButtonStyle =
      "QRadioButton { spacing: 5px; }"
      "QRadioButton::indicator { width: 14px; height: 14px; border: 1px solid palette(text); border-radius: 8px; }"
      "QRadioButton::indicator:hover, QRadioButton::indicator:focus { border-color: palette(highlight); }"
      "QRadioButton::indicator:checked { width: 6px; height: 6px; border: 5px solid palette(highlight);"
      " background: palette(text); }"
      "QRadioButton::indicator:checked:focus { border-color: palette(link); }";
  } // namespace

  QString moduleText(const char *key)
  {
    return QString::fromUtf8(obs_module_text(key));
  }

  QString link(const char *url, const char *textKey)
  {
    return QString("<a href=\"%1\">%2</a>").arg(QString::fromUtf8(url), moduleText(textKey).toHtmlEscaped());
  }

  QLabel *createMutedLabel(const QString &text, QWidget *parent)
  {
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setProperty("class", "text-muted"); // OBS theme class
    return label;
  }

  QLabel *createSettingName(const char *nameKey, QWidget *input, QWidget *parent)
  {
    return createSettingName(moduleText(nameKey), input, parent);
  }

  QLabel *createSettingName(const QString &name, QWidget *input, QWidget *parent)
  {
    auto *label = new QLabel(name, parent);
    label->setBuddy(input);
    input->setAccessibleName(label->text());
    return label;
  }

  QHBoxLayout *createSettingRow(const char *nameKey, const char *descriptionKey, QWidget *input, QWidget *parent)
  {
    return createSettingRow(moduleText(nameKey), moduleText(descriptionKey), input, parent);
  }

  QHBoxLayout *createSettingRow(const QString &name, const QString &description, QWidget *input, QWidget *parent)
  {
    auto *text = new QVBoxLayout();
    text->setSpacing(2);
    text->addWidget(createSettingName(name, input, parent));
    text->addWidget(createMutedLabel(description, parent));
    input->setAccessibleDescription(description);

    auto *row = new QHBoxLayout();
    row->addLayout(text, 1);
    row->addSpacing(16);
    row->addWidget(input, 0, Qt::AlignRight | Qt::AlignVCenter);
    return row;
  }

  QRadioButton *createRadioButton(const char *textKey, QWidget *parent)
  {
    auto *button = new QRadioButton(moduleText(textKey), parent);
    button->setStyleSheet(kRadioButtonStyle);
    return button;
  }

  QVBoxLayout *createOption(QAbstractButton *option, const char *descriptionKey, QWidget *parent)
  {
    QLabel *description = createMutedLabel(moduleText(descriptionKey), parent);
    option->setAccessibleDescription(description->text());

    // A spacer, because the theme resets a label's own margins when it is polished
    auto *indented = new QHBoxLayout();
    indented->setSpacing(0);
    indented->addSpacing(kOptionIndent);
    indented->addWidget(description, 1);

    auto *layout = new QVBoxLayout();
    layout->setSpacing(2);
    layout->addWidget(option);
    layout->addLayout(indented);
    return layout;
  }

  QWidget *createDetailList(const char *titleKey, std::initializer_list<const char *> itemKeys, QWidget *parent)
  {
    auto *content = new QWidget(parent);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(new QLabel(moduleText(titleKey), content));
    for (const char *key : itemKeys)
    {
      layout->addWidget(createMutedLabel(QString::fromUtf8("•  ") + moduleText(key), content));
    }
    return content;
  }

  QFrame *createDivider(QWidget *parent)
  {
    auto *divider = new QFrame(parent);
    divider->setFrameShape(QFrame::HLine);
    divider->setFrameShadow(QFrame::Sunken);
    return divider;
  }

  Notice::Notice(QWidget *parent) : QFrame(parent)
  {
    setProperty("class", "frame-notice"); // OBS theme class

    label = new QLabel(this);
    label->setWordWrap(true);
    label->setOpenExternalLinks(true);

    button = new QPushButton(this);
    button->setAutoDefault(false);
    button->hide();
    connect(button, &QPushButton::clicked, this, &Notice::actionClicked);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->addWidget(label, 1);
    layout->addSpacing(8);
    layout->addWidget(button, 0, Qt::AlignVCenter);
  }

  void Notice::setMessage(Tone tone, const QString &text, const QString &link)
  {
    const char *themeClass = tone == Tone::Warning ? "text-warning" : tone == Tone::Success ? "text-success" : "";
    if (label->property("class").toString() != themeClass)
    {
      label->setProperty("class", themeClass);
      label->style()->unpolish(label); // The theme matches the class only when a widget is polished
      label->style()->polish(label);
    }
    // Plain unless there is a link, because source names are the user's text
    label->setTextFormat(link.isEmpty() ? Qt::PlainText : Qt::RichText);
    label->setText(link.isEmpty() ? text : text.toHtmlEscaped() + " " + link);
    setVisible(!text.isEmpty());
  }

  void Notice::setAction(const QString &text)
  {
    button->setText(text);
    button->setVisible(!text.isEmpty());
  }
} // namespace ReplayBufferPro
