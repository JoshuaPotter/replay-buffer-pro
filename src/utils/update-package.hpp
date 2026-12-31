/**
 * @file update-package.hpp
 * @brief How this copy of the plugin was installed, and which release file updates it
 * @author Joshua Potter
 * @copyright GPL v2 or later
 */

#pragma once

// Qt includes
#include <QJsonArray>
#include <QString>

namespace ReplayBufferPro
{
  /**
   * @brief Where this copy of the plugin is and how it can be updated
   */
  struct Installation
  {
    enum class Kind
    {
      WindowsFolder, ///< <plugins>/replay-buffer-pro/bin/64bit/, updated in place
      MacBundle,     ///< <plugins>/replay-buffer-pro.plugin, updated in place
      UbuntuPackage, ///< The .deb, updated with a command the user runs
      Flatpak,       ///< The Flatpak extension, updated with a command the user runs
      Unknown        ///< Anything else, such as OBS's own program folder or a symlink
    };

    Kind kind = Kind::Unknown;
    QString root;        ///< The plugin's folder or bundle, for the two kinds updated in place
    QString assetSuffix; ///< How the matching release file's name ends; empty when Unknown

    bool updatesInPlace() const { return kind == Kind::WindowsFolder || kind == Kind::MacBundle; }

    /**
     * @brief Works out the kind from where OBS loaded the plugin
     */
    static Installation detect();
  };

  /**
   * @brief A file attached to a GitHub release
   */
  struct UpdatePackage
  {
    QString name;
    QString url;
    QString sha256; ///< GitHub's own checksum of the file, in lowercase hex
    qint64 size = 0;

    bool isValid() const { return !url.isEmpty(); }

    /**
     * @brief Picks an installation's file out of a release's "assets"
     * @return An invalid package when there is no such file, or GitHub lists it without a checksum
     */
    static UpdatePackage find(const QJsonArray &assets, const Installation &installation);

    /**
     * @brief The terminal command that downloads and installs this file; empty for kinds updated in place
     */
    QString command(Installation::Kind kind) const;
  };
} // namespace ReplayBufferPro
