/**
 * @file setting-widgets.cpp
 * @brief Implementation of the properties window's shared building blocks
 */

#include "ui/setting-widgets.hpp"

// OBS includes
#include <obs-module.h>

// Qt includes
#include <QColor>
#include <QEvent>
#include <QHBoxLayout>
#include <QPalette>
#include <QPushButton>
#include <QRadioButton>
#include <QStyle>
#include <QVBoxLayout>

// STL includes
#include <algorithm>
#include <cmath>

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

    constexpr double kMinContrast = 4.5; // WCAG AA, for text of this size

    // WCAG's relative luminance
    double luminance(const QColor &color)
    {
      const auto linear = [](double channel) {
        return channel <= 0.04045 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
      };
      return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
    }

    double contrast(const QColor &a, const QColor &b)
    {
      const auto [darker, lighter] = std::minmax({luminance(a), luminance(b)});
      return (lighter + 0.05) / (darker + 0.05);
    }

    QColor mix(const QColor &from, const QColor &to, int percent)
    {
      const auto channel = [percent](int a, int b) {
        return a + (b - a) * percent / 100;
      };
      return QColor(channel(from.red(), to.red()), channel(from.green(), to.green()), channel(from.blue(), to.blue()));
    }
  } // namespace

  QString moduleText(const char *key)
  {
    return QString::fromUtf8(obs_module_text(key));
  }

  QString link(const char *url, const char *textKey)
  {
    return QString("<a href=\"%1\">%2</a>").arg(QString::fromUtf8(url), moduleText(textKey).toHtmlEscaped());
  }

  ThemedLabel::ThemedLabel(const QString &text, const char *themeClass, QWidget *parent) : QLabel(text, parent)
  {
    setWordWrap(true);
    setProperty("class", themeClass);
  }

  void ThemedLabel::setThemeClass(const char *themeClass)
  {
    if (property("class").toString() == themeClass)
    {
      return;
    }
    setProperty("class", themeClass);
    setStyleSheet({}); // Back to the theme's own color
    style()->unpolish(this); // The theme matches the class only when a widget is polished
    style()->polish(this);
    ensureReadable();
  }

  bool ThemedLabel::event(QEvent *event)
  {
    const bool handled = QLabel::event(event);
    if (event->type() == QEvent::Polish) // The theme has just set the color
    {
      ensureReadable();
    }
    return handled;
  }

  void ThemedLabel::ensureReadable()
  {
    const QPalette colors = window()->palette();
    const QColor background = colors.color(QPalette::Window);
    const QColor text = colors.color(QPalette::WindowText);
    const QColor themed = palette().color(foregroundRole());

    int percent = 0;
    while (percent < 100 && contrast(mix(themed, text, percent), background) < kMinContrast)
    {
      percent += 5;
    }
    if (percent > 0)
    {
      setStyleSheet(QString("color: %1;").arg(mix(themed, text, percent).name()));
    }
  }

  QLabel *createMutedLabel(const QString &text, QWidget *parent)
  {
    return new ThemedLabel(text, "text-muted", parent);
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
    label->setTextFormat(Qt::PlainText); // Source names are the user's text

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

  void Notice::setMessage(Tone tone, const QString &text)
  {
    const char *themeClass = tone == Tone::Warning ? "text-warning" : tone == Tone::Success ? "text-success" : "";
    if (label->property("class").toString() != themeClass)
    {
      label->setProperty("class", themeClass);
      label->style()->unpolish(label); // The theme matches the class only when a widget is polished
      label->style()->polish(label);
    }
    label->setText(text);
    setVisible(!text.isEmpty());
  }

  void Notice::setAction(const char *textKey)
  {
    button->setText(moduleText(textKey));
    button->show();
  }
} // namespace ReplayBufferPro
