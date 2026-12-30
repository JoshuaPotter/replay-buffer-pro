/**
 * @file update-package.cpp
 * @brief Implementation of install detection and release file selection
 */

#include "utils/update-package.hpp"

// OBS includes
#include <obs-module.h>

// Qt includes
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSysInfo>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr const char *kDownloadPrefix = "https://github.com/JoshuaPotter/replay-buffer-pro/releases/download/";

    /**
     * @brief The folder `levels` above a file, or empty if it isn't named `name` or is a symlink
     */
    QString namedParent(const QString &file, int levels, const QString &name)
    {
      QString path = QDir::cleanPath(QDir::fromNativeSeparators(file));
      for (int i = 0; i < levels; i++)
      {
        path = QFileInfo(path).path();
      }
      QFileInfo info(path);
      return info.fileName() == name && !info.isSymLink() ? path : QString();
    }
  } // namespace

  Installation Installation::detect()
  {
    const QString binary =
      QFileInfo(QString::fromUtf8(obs_get_module_binary_path(obs_current_module()))).absoluteFilePath();

    if (binary.endsWith("/bin/64bit/replay-buffer-pro.dll", Qt::CaseInsensitive))
    {
      QString root = namedParent(binary, 3, "replay-buffer-pro");
      if (!root.isEmpty())
      {
        return {Kind::WindowsFolder, root, "-windows-x64.zip"};
      }
    }
    else if (binary.endsWith("/Contents/MacOS/replay-buffer-pro"))
    {
      QString root = namedParent(binary, 3, "replay-buffer-pro.plugin");
      if (!root.isEmpty())
      {
        return {Kind::MacBundle, root, "-macos-universal.pkg"};
      }
    }
    else if (QFileInfo::exists("/.flatpak-info"))
    {
      return {Kind::Flatpak, {}, "-x86_64.flatpak"};
    }
    else if (binary.startsWith("/usr/lib/") && QSysInfo::productType() == "ubuntu")
    {
      return {Kind::UbuntuPackage, {}, QString("-ubuntu%1-linux-gnu.deb").arg(QSysInfo::productVersion())};
    }
    return {};
  }

  UpdatePackage UpdatePackage::find(const QJsonArray &assets, const Installation &installation)
  {
    // The name ends up in a shell command
    static const QRegularExpression safeName("^[A-Za-z0-9][A-Za-z0-9._-]*$");
    static const QRegularExpression checksum("^sha256:([0-9a-f]{64})$");

    if (installation.assetSuffix.isEmpty())
    {
      return {};
    }
    for (const QJsonValue &value : assets)
    {
      const QJsonObject asset = value.toObject();
      UpdatePackage package;
      package.name = asset.value("name").toString();
      package.url = asset.value("browser_download_url").toString();
      package.size = asset.value("size").toInteger();
      const QRegularExpressionMatch digest = checksum.match(asset.value("digest").toString());
      package.sha256 = digest.captured(1);
      if (package.name.endsWith(installation.assetSuffix) && safeName.match(package.name).hasMatch() &&
          package.url.startsWith(kDownloadPrefix) && package.url.endsWith("/" + package.name) &&
          digest.hasMatch() && package.size > 0)
      {
        return package;
      }
    }
    return {};
  }

  QString UpdatePackage::command(Installation::Kind kind) const
  {
    // Ubuntu comes with wget but not curl; most other distributions come with curl
    switch (kind)
    {
    case Installation::Kind::UbuntuPackage:
      return QString("wget %1 && sudo apt install ./%2").arg(url, name);
    case Installation::Kind::Flatpak:
      return QString("curl -fLO %1 && flatpak install --user ./%2").arg(url, name);
    default:
      return {};
    }
  }
} // namespace ReplayBufferPro
