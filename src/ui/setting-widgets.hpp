/**
 * @file setting-widgets.hpp
 * @brief Building blocks shared by the properties window's pages
 */

#pragma once

// Qt includes
#include <QFrame>
#include <QLabel>
#include <QString>

// STL includes
#include <initializer_list>

class QAbstractButton;
class QHBoxLayout;
class QPushButton;
class QRadioButton;
class QVBoxLayout;

namespace ReplayBufferPro
{
  /**
   * @brief A locale string
   */
  QString moduleText(const char *key);

  /**
   * @brief A link to a web page, as rich text
   */
  QString link(const char *url, const char *textKey);

  /**
   * @brief Wrapping text in the color of an OBS theme class, on the window's background
   *
   * Some OBS themes' colors are too faint to read there. Such a color is moved
   * toward the theme's text color until it reaches WCAG AA's contrast.
   */
  class ThemedLabel : public QLabel
  {
    Q_OBJECT

  public:
    ThemedLabel(const QString &text, const char *themeClass, QWidget *parent);

    void setThemeClass(const char *themeClass);

  protected:
    bool event(QEvent *event) override;

  private:
    void ensureReadable();
  };

  /**
   * @brief Wrapping text in the theme's secondary color
   */
  QLabel *createMutedLabel(const QString &text, QWidget *parent);

  /**
   * @brief A setting's name in regular text, tied to its control for screen readers and shortcuts
   */
  QLabel *createSettingName(const char *nameKey, QWidget *input, QWidget *parent);
  QLabel *createSettingName(const QString &name, QWidget *input, QWidget *parent);

  /**
   * @brief A setting with its name and one-line description on the left and its control on the right
   */
  QHBoxLayout *createSettingRow(const char *nameKey, const char *descriptionKey, QWidget *input, QWidget *parent);
  QHBoxLayout *createSettingRow(const QString &name, const QString &description, QWidget *input, QWidget *parent);

  /**
   * @brief A radio button that is visible in every OBS theme
   *
   * OBS's themes don't style radio buttons, and Qt's own are almost invisible
   * on the dark ones.
   */
  QRadioButton *createRadioButton(const char *textKey, QWidget *parent);

  /**
   * @brief A radio button or checkbox with its consequence on the line below
   */
  QVBoxLayout *createOption(QAbstractButton *option, const char *descriptionKey, QWidget *parent);

  /**
   * @brief A titled bullet list of what a choice involves
   */
  QWidget *createDetailList(const char *titleKey, std::initializer_list<const char *> itemKeys, QWidget *parent);

  QFrame *createDivider(QWidget *parent);

  /**
   * @brief A box that says what the current settings mean, with an optional button that acts on it
   *
   * Pages show one only while it applies, so the text that matters stands alone.
   */
  class Notice : public QFrame
  {
    Q_OBJECT

  public:
    enum class Tone
    {
      Info,
      Success,
      Warning
    };

    explicit Notice(QWidget *parent = nullptr);

    /**
     * @brief Replaces the text; an empty one hides the box
     */
    void setMessage(Tone tone, const QString &text);

    /**
     * @brief Adds the button, which emits actionClicked()
     */
    void setAction(const char *textKey);

  signals:
    void actionClicked();

  private:
    QLabel *label;
    QPushButton *button;
  };
} // namespace ReplayBufferPro
