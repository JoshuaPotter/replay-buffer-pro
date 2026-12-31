/**
 * @file update-checker.cpp
 * @brief Implementation of the latest-release check
 */

#include "utils/update-checker.hpp"
#include "utils/http-get.hpp"
#include "utils/logger.hpp"
#include "utils/version-compare.hpp"

// OBS includes
#include <obs.h>

// Qt includes
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QVersionNumber>

namespace ReplayBufferPro
{
  namespace
  {
    constexpr const char *kLatestReleaseApi =
      "https://api.github.com/repos/JoshuaPotter/replay-buffer-pro/releases/latest";
    // A file of the repository at a release's tag
    constexpr const char *kFileTemplate = "https://raw.githubusercontent.com/JoshuaPotter/replay-buffer-pro/%1/%2";
    constexpr const char *kChangelogFile = "site/src/content/changelog.md";
    constexpr long kTimeoutSeconds = 20;
    constexpr size_t kMaxResponseBytes = 1024 * 1024;

    UpdateChecker::Result failed(const QString &error)
    {
      UpdateChecker::Result result;
      result.status = UpdateChecker::Result::Status::Failed;
      result.error = error;
      return result;
    }

    /**
     * @brief Major and minor version of the running OBS
     *
     * OBS refuses a plugin built for a later one, and ignores the patch part.
     */
    QVersionNumber runningObs()
    {
      const uint32_t version = obs_get_version();
      return QVersionNumber(static_cast<int>(version >> 24), static_cast<int>((version >> 16) & 0xff));
    }
  } // namespace

  UpdateChecker::UpdateChecker(QObject *parent) : QObject(parent) {}

  UpdateChecker::~UpdateChecker()
  {
    cancelled = true;
    if (worker.joinable())
    {
      worker.join();
    }
  }

  void UpdateChecker::check()
  {
    if (running)
    {
      return;
    }
    if (worker.joinable())
    {
      worker.join(); // The last check's thread, already done
    }

    running = true;
    cancelled = false;
    worker = std::thread([this]() {
      Result result = fetchLatest();
      // Dropped if the checker is destroyed before the event runs
      QMetaObject::invokeMethod(this, [this, result]() {
        running = false;
        emit finished(result);
      }, Qt::QueuedConnection);
    });
  }

  UpdateChecker::Result UpdateChecker::fetchLatest()
  {
    const HttpResult response = httpGet(kLatestReleaseApi, kMaxResponseBytes, kTimeoutSeconds, cancelled);
    if (!response.ok())
    {
      if (!cancelled)
      {
        Logger::warning("UPDATE CHECK: failed reason=%s", response.error.toUtf8().constData());
      }
      return failed(response.error);
    }

    const QJsonObject release = QJsonDocument::fromJson(response.body).object();
    QString tag = release.value("tag_name").toString();
    std::optional<int> comparison = compareVersions(tag.toStdString(), PLUGIN_VERSION);
    if (!comparison)
    {
      Logger::warning("UPDATE CHECK: failed reason=unrecognized-tag tag=\"%s\"", tag.toUtf8().constData());
      return failed("unrecognized release");
    }

    Result result;
    result.latestVersion = tag.startsWith('v', Qt::CaseInsensitive) ? tag.mid(1) : tag;
    // A development build newer than the latest release is up to date
    result.status = *comparison > 0 ? Result::Status::UpdateAvailable : Result::Status::UpToDate;
    Logger::info("UPDATE CHECK: current=%s latest=%s update=%s", PLUGIN_VERSION,
                 result.latestVersion.toUtf8().constData(), *comparison > 0 ? "yes" : "no");
    if (result.status == Result::Status::UpdateAvailable)
    {
      findPackage(result, release, tag);
      // Only for reading, so the update is offered without it too
      const HttpResult changelog =
        httpGet(QString(kFileTemplate).arg(tag, kChangelogFile), kMaxResponseBytes, kTimeoutSeconds, cancelled);
      result.changes = changelogBetween(changelog.body.toStdString(), PLUGIN_VERSION, tag.toStdString());
    }
    return result;
  }

  void UpdateChecker::findPackage(Result &result, const QJsonObject &release, const QString &tag)
  {
    result.installation = Installation::detect();
    result.package = UpdatePackage::find(release.value("assets").toArray(), result.installation);
    if (!result.package.isValid() || !result.installation.updatesInPlace())
    {
      return; // Linux's package managers check the OBS version themselves
    }

    // The OBS version a release is built against is in its buildspec.json
    const HttpResult response =
      httpGet(QString(kFileTemplate).arg(tag, "buildspec.json"), kMaxResponseBytes, kTimeoutSeconds, cancelled);
    const QString required = QJsonDocument::fromJson(response.body)
                               .object().value("dependencies")
                               .toObject().value("obs-studio")
                               .toObject().value("version").toString();
    const QVersionNumber version = QVersionNumber::fromString(required);
    if (version.isNull())
    {
      Logger::warning("UPDATE CHECK: can't install here reason=unknown-obs-requirement");
      result.package = {};
    }
    else if (QVersionNumber(version.majorVersion(), version.minorVersion()) > runningObs())
    {
      Logger::info("UPDATE CHECK: can't install here reason=needs-obs-%s", required.toUtf8().constData());
      result.requiredObs = required;
      result.package = {};
    }
  }

} // namespace ReplayBufferPro
