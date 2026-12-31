/**
 * @file update-installer.cpp
 * @brief Implementation of the in-place update
 */

#include "utils/update-installer.hpp"
#include "utils/file-swap.hpp"
#include "utils/http-get.hpp"
#include "utils/logger.hpp"

// OBS includes
#include <obs-module.h>
#include <util/bmem.h>

// Qt includes
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>

// STL includes
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr qint64 kMaxPackageBytes = 64 * 1024 * 1024;
    constexpr long kDownloadTimeoutSeconds = 300;
    constexpr int kExtractTimeoutMs = 60 * 1000;
    constexpr const char *kStagedSuffix = ".rbp-new";
    constexpr const char *kBackupSuffix = ".rbp-old";
    constexpr const char *kWorkFolderPrefix = "update-";
    constexpr const char *kMacBackupName = "replaced.plugin";

    std::mutex pendingMutex;
    std::mutex installMutex; // Held while files are downloaded and swapped
    QString pending; ///< Written by the worker, so closing the window at that moment doesn't lose it

    std::filesystem::path toPath(const QString &path) { return std::filesystem::path(path.toStdU16String()); }

    /**
     * @brief The plugin's settings folder, where updates are unpacked
     *
     * On macOS it is on the same volume as the plugins folder, so the new
     * bundle can be renamed into place.
     */
    QString workRoot()
    {
      char *path = obs_module_config_path("");
      QString root = QDir::cleanPath(QString::fromUtf8(path ? path : ""));
      bfree(path);
      return root;
    }

    /**
     * @brief Unpacks a package into a folder with a tool that is part of the operating system
     */
    QString extract(const QString &folder, const QString &fileName, Installation::Kind kind,
                    const std::atomic<bool> &cancelled)
    {
      QProcess process;
      // Relative names, because tar.exe can't open every path outside the system's code page
      process.setWorkingDirectory(folder);
      if (kind == Installation::Kind::WindowsFolder)
      {
        process.start(qEnvironmentVariable("SystemRoot", "C:/Windows") + "/System32/tar.exe", {"-xf", fileName});
      }
      else
      {
        process.start("/usr/sbin/pkgutil", {"--expand-full", fileName, "expanded"});
      }
      if (!process.waitForStarted())
      {
        return "extract: " + process.errorString();
      }
      QElapsedTimer timer;
      timer.start();
      while (!process.waitForFinished(100) && process.state() != QProcess::NotRunning)
      {
        if (cancelled || timer.hasExpired(kExtractTimeoutMs))
        {
          process.kill();
          process.waitForFinished();
          return cancelled ? "cancelled" : "extract: timed out";
        }
      }
      if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
      {
        Logger::warning("UPDATE: extract output=\"%s\"", process.readAllStandardError().left(500).constData());
        return QString("extract: exit code %1").arg(process.exitCode());
      }
      return {};
    }

    /**
     * @brief Copies the new files beside the current ones, the library last
     */
    QString stageWindows(const QString &extracted, const QString &root, std::vector<FileSwap> &swaps)
    {
      const QDir source(extracted + "/replay-buffer-pro");
      const QString library = "bin/64bit/replay-buffer-pro.dll";
      if (!source.exists(library))
      {
        return "package has no plugin";
      }

      QStringList files;
      QDirIterator iterator(source.path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
      while (iterator.hasNext())
      {
        files << source.relativeFilePath(iterator.next());
      }
      files.removeAll(library);
      files << library;

      for (const QString &file : files)
      {
        const QString target = root + "/" + file;
        const QString staged = target + kStagedSuffix;
        QFile::remove(staged);
        QFile copy(source.filePath(file));
        if (!QDir().mkpath(QFileInfo(target).path()) || !copy.copy(staged))
        {
          return "couldn't write to the plugin folder";
        }
        swaps.push_back({toPath(staged), toPath(target), toPath(target + kBackupSuffix)});
      }
      return {};
    }

    QString stageMac(const QString &extracted, const QString &root, std::vector<FileSwap> &swaps)
    {
      QDirIterator iterator(extracted + "/expanded", {"replay-buffer-pro.plugin"}, QDir::Dirs,
                            QDirIterator::Subdirectories);
      if (!iterator.hasNext())
      {
        return "package has no plugin";
      }
      const QString bundle = iterator.next();
      if (!QFileInfo(bundle + "/Contents/MacOS/replay-buffer-pro").isExecutable())
      {
        return "package has no plugin";
      }
      // OBS looks at everything in its plugins folder, so the old bundle leaves it
      swaps.push_back({toPath(bundle), toPath(root), toPath(workRoot() + "/" + kMacBackupName)});
      return {};
    }
  } // namespace

  UpdateInstaller::UpdateInstaller(QObject *parent) : QObject(parent) {}

  UpdateInstaller::~UpdateInstaller()
  {
    cancelled = true;
    if (worker.joinable())
    {
      worker.join();
    }
  }

  QString UpdateInstaller::pendingVersion()
  {
    std::lock_guard<std::mutex> lock(pendingMutex);
    return pending;
  }

  void UpdateInstaller::install(const QString &version, const UpdatePackage &package,
                                const Installation &installation)
  {
    if (running || !package.isValid() || !installation.updatesInPlace())
    {
      return;
    }
    if (worker.joinable())
    {
      worker.join(); // The last attempt's thread, already done
    }

    running = true;
    cancelled = false;
    worker = std::thread([this, version, package, installation]() {
      // The startup dialog and the Updates page can both be open
      std::unique_lock<std::mutex> lone(installMutex, std::try_to_lock);
      const bool inPlace = lone.owns_lock() && !pendingVersion().isEmpty();
      const QString error = inPlace ? QString() : lone.owns_lock() ? run(package, installation) : "already updating";
      if (inPlace)
      {
        Logger::info("UPDATE: already installed, loads when OBS restarts");
      }
      else if (error.isEmpty())
      {
        Logger::info("UPDATE: installed version=%s, loads when OBS restarts", version.toUtf8().constData());
        std::lock_guard<std::mutex> lock(pendingMutex);
        pending = version;
      }
      else
      {
        Logger::warning("UPDATE: failed version=%s reason=%s", version.toUtf8().constData(),
                        error.toUtf8().constData());
      }
      // Dropped if the installer is destroyed before the event runs
      QMetaObject::invokeMethod(this, [this, error]() {
        running = false;
        emit finished(error);
      }, Qt::QueuedConnection);
    });
  }

  QString UpdateInstaller::run(const UpdatePackage &package, const Installation &installation)
  {
    if (package.size > kMaxPackageBytes)
    {
      return "package too large";
    }

    int lastPercent = -1;
    const HttpResult download = httpGet(
      package.url, static_cast<size_t>(package.size), kDownloadTimeoutSeconds, cancelled,
      [this, &package, &lastPercent](qint64 received) {
        const int percent = static_cast<int>(received * 100 / package.size);
        if (percent != lastPercent)
        {
          lastPercent = percent;
          QMetaObject::invokeMethod(this, [this, percent]() { emit progressChanged(percent); }, Qt::QueuedConnection);
        }
      });
    if (!download.ok())
    {
      return download.error;
    }
    if (QCryptographicHash::hash(download.body, QCryptographicHash::Sha256).toHex() != package.sha256.toLatin1())
    {
      return "checksum mismatch";
    }

    QDir().mkpath(workRoot());
    QTemporaryDir folder(workRoot() + "/" + kWorkFolderPrefix + "XXXXXX");
    if (!folder.isValid())
    {
      return "couldn't create a folder: " + folder.errorString();
    }
    const QString fileName = "package" + QFileInfo(package.name).suffix().prepend('.');
    QFile file(folder.filePath(fileName));
    if (!file.open(QIODevice::WriteOnly) || file.write(download.body) != download.body.size() || !file.flush())
    {
      return "couldn't save the download: " + file.errorString();
    }
    file.close();

    QString error = extract(folder.path(), fileName, installation.kind, cancelled);
    if (!error.isEmpty())
    {
      return error;
    }

    std::vector<FileSwap> swaps;
    error = installation.kind == Installation::Kind::WindowsFolder
              ? stageWindows(folder.path(), installation.root, swaps)
              : stageMac(folder.path(), installation.root, swaps);
    if (error.isEmpty())
    {
      error = cancelled ? QString("cancelled") : QString::fromStdString(swapFiles(swaps));
    }
    if (!error.isEmpty())
    {
      std::error_code ignored;
      for (const FileSwap &swap : swaps)
      {
        std::filesystem::remove_all(swap.staged, ignored);
      }
    }
    return error;
  }

  void UpdateInstaller::removeLeftovers()
  {
    const Installation installation = Installation::detect();
    if (!installation.updatesInPlace())
    {
      return;
    }

    int removed = 0;
    if (installation.kind == Installation::Kind::WindowsFolder)
    {
      QDirIterator iterator(installation.root, {QString("*") + kStagedSuffix, QString("*") + kBackupSuffix},
                            QDir::Files, QDirIterator::Subdirectories);
      while (iterator.hasNext())
      {
        removed += QFile::remove(iterator.next());
      }
    }
    QDir work(workRoot());
    for (const QString &name :
         work.entryList({QString(kWorkFolderPrefix) + "*", kMacBackupName}, QDir::Dirs | QDir::NoDotAndDotDot))
    {
      removed += QDir(work.filePath(name)).removeRecursively();
    }
    if (removed > 0)
    {
      Logger::info("UPDATE: running version=%s, removed %d leftover item(s) of the last update", PLUGIN_VERSION,
                   removed);
    }
  }
} // namespace ReplayBufferPro
