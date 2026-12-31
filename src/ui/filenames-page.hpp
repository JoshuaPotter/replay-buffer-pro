/**
 * @file filenames-page.hpp
 * @brief Properties page for how clips are named
 */

#pragma once

// Qt includes
#include <QWidget>

// STL includes
#include <string>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace ReplayBufferPro
{
  class ThemedLabel;
  struct ProgramInfo;

  /**
   * @brief Turns custom filenames on and edits their format, with a live preview
   *
   * The preview is built by the code that names clips, from what OBS shows
   * now. The line under "Filename format" says when the format needs attention.
   */
  class FilenamesPage : public QWidget
  {
    Q_OBJECT

  public:
    FilenamesPage(bool customFilenames, const std::string &filenameTemplate, const std::string &titleFallback,
                  QWidget *parent = nullptr);

    bool customFilenames() const;

    /**
     * @brief The format, or the default when the field is empty
     */
    std::string filenameTemplate() const;
    std::string titleFallback() const;

    /**
     * @brief Shows the default in a field left empty
     */
    void fillDefaults();

  signals:
    void changed();

  private:
    QCheckBox *enabledCheckBox;
    ThemedLabel *previewLabel;
    QWidget *editor; ///< Everything that only matters while custom filenames are on
    ThemedLabel *formatNote; ///< What the format does, or what is wrong with it
    QLineEdit *formatInput;
    QPushButton *formatReset;
    QLineEdit *titleInput;
    QPushButton *titleReset;
    QLabel *titleNote;

    QWidget *createEditor(const std::string &filenameTemplate, const std::string &titleFallback);
    void insertToken(const QString &token);
    void refresh();
    void refreshIssue(const std::string &format, const std::string &fallback, const ProgramInfo &program);
  };
} // namespace ReplayBufferPro
