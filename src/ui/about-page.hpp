/**
 * @file about-page.hpp
 * @brief The properties window's About page: version, links and ways to get in touch
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QWidget>

namespace ReplayBufferPro
{
  class AboutPage : public QWidget
  {
    Q_OBJECT

  public:
    explicit AboutPage(QWidget *parent = nullptr);
  };
} // namespace ReplayBufferPro
