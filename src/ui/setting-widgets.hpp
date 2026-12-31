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

    /**
     * @brief Replaces the text, for a description that says what applies now
     */
    void setMessage(const QString &text, const char *themeClass = "text-muted");

  protected:
    bool event(QEvent *event) override;

  private:
    void ensureReadable();
  };

  /**
   * @brief Wrapping text in the theme's secondary color
   */
  ThemedLabel *createMutedLabel(const QString &text, QWidget *parent);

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
  QHBoxLayout *createSettingRow(const QString &name, QLabel *description, QWidget *input, QWidget *parent);

  /**
   * @brief A radio button that is visible in every OBS theme
   *
   * OBS's themes don't style radio buttons, and Qt's own are almost invisible
   * on the dark ones.
   */
  QRadioButton *createRadioButton(const char *textKey, QWidget *parent);

  /**
   * @brief A radio button or checkbox with its consequence on the line below, and optionally its status below that
   */
  QVBoxLayout *createOption(QAbstractButton *option, const char *descriptionKey, QWidget *parent,
                            QLabel *status = nullptr);

  /**
   * @brief A titled list of what a choice involves
   */
  QWidget *createDetailList(const char *titleKey, std::initializer_list<const char *> itemKeys, QWidget *parent);

  QFrame *createDivider(QWidget *parent);
} // namespace ReplayBufferPro
