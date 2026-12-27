/**
 * @file replay-buffer-manager.cpp
 * @brief Implementation of replay buffer management for the Replay Buffer Pro plugin
 */

#include "managers/replay-buffer-manager.hpp"
#include "managers/settings-manager.hpp"
#include "config/config.hpp"
#include "utils/duration-format.hpp"
#include "utils/filename-format.hpp"
#include "utils/logger.hpp"
#include "utils/status-reporter.hpp"
#include "utils/video-trimmer.hpp"

// OBS includes
#include <util/config-file.h>
#include <util/platform.h>

// Qt includes
#include <QMessageBox>
#include <QString>

// STL includes
#include <algorithm>
#include <chrono>
#include <initializer_list>
#include <string_view>

namespace ReplayBufferPro
{
  namespace
  {
    /**
     * @brief Splits a path into everything before the extension and the extension
     *
     * Only considers a dot that falls inside the file name, so a directory such
     * as "C:/clips.old/replay" is not mistaken for an extension.
     */
    void splitExtension(const std::string &path, std::string *stem, std::string *extension)
    {
      const size_t separator = path.find_last_of("/\\");
      const size_t nameStart = (separator == std::string::npos) ? 0 : separator + 1;
      const size_t dot = path.find_last_of('.');

      if (dot != std::string::npos && dot > nameStart)
      {
        *stem = path.substr(0, dot);
        *extension = path.substr(dot);
      }
      else
      {
        *stem = path;
        extension->clear();
      }
    }

    /**
     * @brief Fills in the date, time and OBS's other patterns, and leaves the plugin's tokens for later
     */
    std::string expandObsPatterns(const std::string &format)
    {
      char *formatted = os_generate_formatted_filename(nullptr, true, escapeFilenameTokens(format).c_str());
      const std::string expanded = formatted ? formatted : "";
      bfree(formatted);
      return expanded;
    }

    /**
     * @brief The format OBS names replays with: its Filename Formatting between the replay prefix and suffix
     */
    std::string obsReplayFormat()
    {
      config_t *config = obs_frontend_get_profile_config();
      auto read = [config](const char *section, const char *key) {
        const char *value = config ? config_get_string(config, section, key) : nullptr;
        return std::string(value ? value : "");
      };
      std::string prefix = read("SimpleOutput", "RecRBPrefix"); // Advanced mode uses these too
      std::string suffix = read("SimpleOutput", "RecRBSuffix");
      if (!prefix.empty() && prefix.back() != ' ')
      {
        prefix += ' ';
      }
      if (!suffix.empty() && suffix.front() != ' ')
      {
        suffix.insert(0, " ");
      }
      return prefix + read("Output", "FilenameFormatting") + suffix;
    }

    /**
     * @brief Applies the custom filename format to a clip's path
     * @param path Path the clip gets without a custom name
     * @param custom What the custom name is made from
     * @return Path in the same folder with the same extension; path itself when
     *         custom filenames are off or the format expands to nothing
     */
    std::string renamedPath(const std::string &path, const CustomName &custom)
    {
      if (custom.format.empty())
      {
        return path;
      }

      std::string stem;
      std::string extension;
      splitExtension(path, &stem, &extension);
      const size_t slash = stem.find_last_of("/\\");
      const size_t nameStart = slash == std::string::npos ? 0 : slash + 1;
      const std::string directory = stem.substr(0, nameStart);

      FilenameTokens tokens;
      tokens.title = custom.program.title;
      tokens.executable = custom.program.executable;
      tokens.captureSource = custom.program.captureSource;
      tokens.scene = custom.program.scene;
      if (tokens.title.empty())
      {
        tokens.title = expandFilenameFormat(custom.titleFallback, tokens, Config::MAX_FILENAME_LENGTH);
      }

      // The clip is numbered and written as a partial file under this name, so
      // leave room for both. Windows counts a path in UTF-16 units, never more
      // than the name's UTF-8 bytes. A deep folder can leave less room than the
      // normal name takes, and that name is known to work there.
      const int directoryLength = static_cast<int>(QString::fromStdString(directory).size());
      const int room = std::min(Config::MAX_FILENAME_LENGTH, Config::MAX_PATH_LENGTH - directoryLength) -
                       static_cast<int>(extension.size() + std::char_traits<char>::length(Config::TRIM_PARTIAL_SUFFIX)) -
                       Config::FILENAME_NUMBER_RESERVE;
      const int normalLength = static_cast<int>(stem.size() - nameStart);

      const std::string name =
          expandFilenameFormat(custom.format, tokens, static_cast<size_t>(std::max(room, normalLength)));
      if (name.empty())
      {
        return path;
      }
      return directory + name + extension;
    }

    /**
     * @brief Reads a capture source's name, and the program it shows if it can tell ("get_hooked")
     * @return false when the source reports that it is capturing nothing
     */
    bool readCapturedProgram(obs_source_t *source, ProgramInfo *program)
    {
      calldata_t data;
      calldata_init(&data);
      // Display captures, and macOS's and PipeWire's window captures, can't tell
      const bool canTell = proc_handler_call(obs_source_get_proc_handler(source), "get_hooked", &data);
      const bool capturing = !canTell || calldata_bool(&data, "hooked");
      if (capturing)
      {
        // Null when the source can't tell, or the window has no title
        const char *title = calldata_string(&data, "title");
        const char *executable = calldata_string(&data, "executable");
        const char *sourceName = obs_source_get_name(source);
        program->title = title ? title : "";
        program->executable = executable ? executable : "";
        program->captureSource = sourceName ? sourceName : "";
      }
      calldata_free(&data);
      return capturing;
    }

    /**
     * @brief Finds the program on screen in OBS right now, and the active scene
     *
     * Only looks at what is visible in the live scene, and skips sources that
     * say they capture nothing. macOS's and PipeWire's window captures can't
     * say, so theirs count after the window closes. The lowest game capture wins,
     * then the lowest window capture: windows on top are often chat or other overlays.
     * Display captures come last, because they are often behind a game or window.
     *
     * @return Empty title, executable and capture source when nothing is being captured
     */
    ProgramInfo capturedProgram()
    {
      // Channel 0 is what viewers see, through the scene transition. During a
      // transition the active source is the new scene. Scenes are locked while they list their
      // sources, bottom to top, so ask the sources only once that is done.
      std::vector<OBSSourceAutoRelease> visible;
      OBSSourceAutoRelease transition = obs_get_output_source(0);
      OBSSourceAutoRelease live = obs_transition_get_active_source(transition);
      if (live)
      {
        obs_source_enum_active_tree(
            live,
            [](obs_source_t *, obs_source_t *source, void *param) {
              static_cast<std::vector<OBSSourceAutoRelease> *>(param)->emplace_back(obs_source_get_ref(source));
            },
            &visible);
      }

      ProgramInfo program;
      auto readLowest = [&](std::initializer_list<std::string_view> ids) {
        return std::any_of(visible.begin(), visible.end(), [&](const OBSSourceAutoRelease &source) {
          const char *sourceId = obs_source_get_unversioned_id(source);
          return sourceId && std::find(ids.begin(), ids.end(), sourceId) != ids.end() &&
                 readCapturedProgram(source, &program);
        });
      };
      // Windows and macOS share window_capture; the rest of each list is macOS's and Linux's own.
      // macOS's screen_capture and PipeWire's screen capture can also show a single window.
      if (!readLowest({"game_capture"}) &&
          !readLowest({"window_capture", "xcomposite_input", "pipewire-window-capture-source"}))
      {
        readLowest({"monitor_capture", "screen_capture", "display_capture", "xshm_input", "xshm_input_v2",
                    "pipewire-screen-capture-source", "pipewire-desktop-capture-source"});
      }

      // In studio mode this is the live scene, not the preview
      OBSSourceAutoRelease scene = obs_frontend_get_current_scene();
      const char *sceneName = obs_source_get_name(scene);
      program.scene = sceneName ? sceneName : "";
      return program;
    }

    /**
     * @brief Records what a clip's custom name is made from, at the moment of the press
     *
     * OBS can take a long time to write the file, so the date and the program on
     * screen are read now rather than when the clip gets its name.
     *
     * @param format Filename format, empty when custom filenames are off
     * @param titleFallback Title for clips without a window title, may be empty
     */
    CustomName customNameAtPress(const std::string &format, const std::string &titleFallback)
    {
      CustomName custom;
      if (!format.empty())
      {
        custom.format = expandObsPatterns(format);
        custom.titleFallback = expandObsPatterns(titleFallback);
        custom.program = capturedProgram();
      }
      return custom;
    }

    /**
     * @brief Runs a function when it goes out of scope
     */
    template <typename F>
    struct ScopeExit
    {
      F run;
      ~ScopeExit() { run(); }
    };
    template <typename F>
    ScopeExit(F) -> ScopeExit<F>;

    /**
     * @brief Quotes a path for a log line
     */
    std::string quoted(const std::string &value)
    {
      return "'" + value + "'";
    }
  } // namespace

  //=============================================================================
  // CONSTRUCTORS & DESTRUCTOR
  //=============================================================================

  ReplayBufferManager::ReplayBufferManager(QObject *parent)
      : QObject(parent),
        // Runs on OBS's interleave thread: post and return, never block
        ring([this](uint64_t captureId) {
          QMetaObject::invokeMethod(
              this, [this, captureId]() { completeCapture(captureId); }, Qt::QueuedConnection);
        })
  {
    // Not subscribed here: the manager is built in obs_module_post_load, before
    // OBS creates its output handler. REPLAY_BUFFER_STARTED and every save
    // request subscribe instead, once the buffer is active.
    watchdog = new QTimer(this);
    watchdog->setSingleShot(true);
    connect(watchdog, &QTimer::timeout, this, [this]() { onWatchdogTick(); });

    worker = std::thread([this]() { workerLoop(); });
  }

  ReplayBufferManager::~ReplayBufferManager()
  {
    shutdown();

    {
      std::lock_guard<std::mutex> lock(jobMutex);
      stopping = true;
    }
    jobCv.notify_all();

    if (worker.joinable())
    {
      worker.join();
    }
  }

  //=============================================================================
  // PROPERTIES WINDOW QUERIES
  //=============================================================================

  std::string ReplayBufferManager::previewName(const std::string &format, const std::string &fallback,
                                               ProgramInfo *program)
  {
    if (format.empty())
    {
      return expandObsPatterns(obsReplayFormat()) + Config::TRIM_OUTPUT_SUFFIX;
    }
    const CustomName custom = customNameAtPress(format, fallback);
    *program = custom.program;
    return renamedPath("", custom);
  }

  ReplayBufferManager::MemorySupport ReplayBufferManager::memorySupport()
  {
    if (!obs_frontend_replay_buffer_active())
    {
      return MemorySupport::Unknown;
    }
    OBSOutputAutoRelease rb(obs_frontend_get_replay_buffer_output());
    ClipStreams streams;
    std::string unsupported;
    return rb && ClipWriter::describeStreams(rb, &streams, &unsupported) ? MemorySupport::Supported
                                                                         : MemorySupport::Unsupported;
  }

  //=============================================================================
  // REPLAY BUFFER OPERATIONS
  //=============================================================================

  bool ReplayBufferManager::saveSegment(int duration, QWidget *parent)
  {
    if (!obs_frontend_replay_buffer_active())
    {
      if (parent)
      {
        QMessageBox::warning(parent, obs_module_text("Warning"),
                             obs_module_text("ReplayBufferNotActive"));
      }
      return false;
    }

    SettingsManager settingsManager;
    int currentBufferLength = settingsManager.getCurrentBufferLength();

    if (duration > currentBufferLength)
    {
      if (parent)
      {
        QMessageBox::warning(parent, obs_module_text("Warning"),
                             QString(obs_module_text("CannotSaveSegment"))
                                 .arg(duration)
                                 .arg(currentBufferLength));
      }
      return false;
    }

    if (inMemoryClips)
    {
      if (const std::optional<bool> handled = saveFromMemory(duration))
      {
        return *handled;
      }
    }

    return requestSave(duration);
  }

  bool ReplayBufferManager::saveFullBuffer(QWidget *parent)
  {
    if (obs_frontend_replay_buffer_active())
    {
      // A 0 duration is an explicit do-not-trim marker. It occupies the
      // request slot like any other save, so the resulting file is never
      // attributed a trim duration.
      return requestSave(0);
    }
    else if (parent)
    {
      QMessageBox::warning(parent, obs_module_text("Error"),
                           obs_module_text("ReplayBufferNotActive"));
    }
    return false;
  }

  void ReplayBufferManager::handleFrontendEvent(obs_frontend_event event)
  {
    switch (event)
    {
    case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
      // OBS reads its limits only when the buffer starts. A restart whose
      // stop was suppressed is caught by the ring itself, from the timeline
      // starting over, which expires the captures still open.
      ring.refreshLimits();
      // Subscribe now rather than at the first press, so saves from outside
      // the plugin are logged from the start
      ensureSubscribed();
      break;
    case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
      // Only STOPPED clears state: while the buffer is merely stopping, packets
      // still flow and an armed save can still fire.
      handleBufferStopped();
      break;
    default:
      break;
    }
  }

  void ReplayBufferManager::setInMemoryClips(bool enabled)
  {
    if (enabled == inMemoryClips)
    {
      return;
    }
    inMemoryClips = enabled;
    Logger::info("In-memory clips %s", enabled ? "enabled" : "disabled");

    if (enabled)
    {
      ensureSubscribed();
    }
    else
    {
      closeCaptures("in-memory-disabled", true);
      ring.attach(nullptr);
    }
  }

  void ReplayBufferManager::setFilenameTemplate(const std::string &value, const std::string &fallback)
  {
    filenameTemplate = value;
    titleFallback = fallback;
  }

  void ReplayBufferManager::shutdown()
  {
    if (shutDown)
    {
      return;
    }
    shutDown = true;

    // Waits for a packet callback already running, so none is running or can
    // start once this returns
    closeCaptures("shutdown", false);
    ring.attach(nullptr);

    if (watchdog)
    {
      watchdog->stop();
    }

    // Waits for a saved callback already running on the mux thread, so none
    // is running or can start once this returns.
    savedSignal.Disconnect();
    subscribedOutput = static_cast<obs_output_t *>(nullptr);

    abandonAll("shutdown");
  }

  //=============================================================================
  // REQUEST TRACKING
  //=============================================================================

  bool ReplayBufferManager::requestSave(int duration)
  {
    if (shutDown)
    {
      return false;
    }

    // Refusing here, before anything is recorded, is what keeps a save OBS
    // would silently drop from lingering and claiming somebody else's file.
    if (const char *refusal = armRefusalReason())
    {
      reportSkipped(refusal, newRequest(duration), false);
      return false;
    }

    // Listen to the output about to be armed, even if OBS suppressed the
    // lifecycle event that would normally have told us about it
    ensureSubscribed();

    if (!outstanding)
    {
      if (isFileStarted())
      {
        // Something else is writing (or has just written) a file this plugin
        // did not ask for. Its saved signal will arrive first, so hold ours
        // back until that file has been accounted for.
        waitBehindForeign(newRequest(duration, nextGeneration++));
        return true;
      }

      arm(newRequest(duration, nextGeneration++));
      return true;
    }

    if (!outstanding->foreign && !isFileStarted())
    {
      // OBS has not started our file yet, so another save() would only
      // overwrite the same save_ts. Fold the press into the outstanding
      // request instead; the newest press decides the duration.
      const SaveRequest press = newRequest(duration);
      const int previous = outstanding->duration;
      outstanding->duration = duration;
      outstanding->requestedAtNs = press.requestedAtNs;
      outstanding->pauseAtRequestNs = press.pauseAtRequestNs;
      outstanding->heldNs = 0;
      outstanding->name = press.name;
      logState("folded", *outstanding, " previous=" + std::to_string(previous) + "s");
      return true;
    }

    // A file is being written. OBS would hold this press until that write
    // finishes anyway; holding it here keeps each file paired with its request.
    const std::string replaced =
        deferred ? " replaced=" + std::to_string(deferred->generation) : std::string(" replaced=none");
    deferred = newRequest(duration, nextGeneration++);
    logState("deferred", *deferred, replaced);
    return true;
  }

  ReplayBufferManager::SaveRequest ReplayBufferManager::newRequest(int duration, uint64_t generation) const
  {
    SaveRequest request;
    request.duration = duration;
    request.requestedAtNs = os_gettime_ns();
    request.pauseAtRequestNs = encoderPauseOffsetNs();
    request.generation = generation;
    request.name = customNameAtPress(filenameTemplate, titleFallback);
    return request;
  }

  uint64_t ReplayBufferManager::encoderPauseOffsetNs()
  {
    // The frontend API dereferences OBS's output handler unchecked; an active
    // buffer guarantees it exists
    if (!obs_frontend_replay_buffer_active())
    {
      return 0;
    }

    OBSOutputAutoRelease rb(obs_frontend_get_replay_buffer_output());
    return rb ? obs_encoder_get_pause_offset(obs_output_get_video_encoder(rb)) : 0;
  }

  void ReplayBufferManager::arm(const SaveRequest &request)
  {
    // State first: save() is synchronous from the main thread, so the request
    // must already be outstanding if anything reacts to it.
    setOutstanding(request);

    logState("armed", *outstanding);
    obs_frontend_replay_buffer_save();
  }

  void ReplayBufferManager::setOutstanding(SaveRequest request)
  {
    const uint64_t now = os_gettime_ns();
    request.armedAtNs = now;
    request.graceStartNs = now;
    request.stallWarned = false;
    outstanding = request;

    // Restarts any tick still pending for a previous request
    watchdog->start(Config::SAVE_WATCHDOG_GRACE_MS);
  }

  void ReplayBufferManager::waitBehindForeign(const SaveRequest &next)
  {
    SaveRequest placeholder;
    placeholder.foreign = true;
    setOutstanding(placeholder);

    deferred = next;
    logState("waiting-foreign", next);
  }

  void ReplayBufferManager::promoteDeferred()
  {
    if (outstanding || !deferred)
    {
      return;
    }

    SaveRequest next = *deferred;
    deferred.reset();

    if (const char *refusal = armRefusalReason())
    {
      reportSkipped(refusal, next, true);
      return;
    }

    ensureSubscribed();

    if (isFileStarted())
    {
      // A foreign save got in between our completion and now
      waitBehindForeign(next);
      return;
    }

    // A held request is issued late, so its file ends that much recorded time
    // after the press, and the trim pulls the clip's end back by the same
    // amount. Time spent with recording paused produced no frames, so it is
    // not in the file and does not count. The pause offset only grows when a
    // pause ends, and the check above refuses to issue while paused, so the
    // difference is exactly the pause time since the press. It resets if the
    // encoder restarts, hence the clamp.
    const uint64_t waitedNs = os_gettime_ns() - next.requestedAtNs;
    const uint64_t pauseNow = encoderPauseOffsetNs();
    const uint64_t pausedNs = (pauseNow > next.pauseAtRequestNs) ? pauseNow - next.pauseAtRequestNs : 0;
    next.heldNs = (waitedNs > pausedNs) ? waitedNs - pausedNs : 0;

    std::string held = " delayed=" + QString::number(static_cast<double>(next.heldNs) / 1e9, 'f', 1).toStdString() + "s";
    if (pausedNs > 0)
    {
      held += " paused=" + QString::number(static_cast<double>(pausedNs) / 1e9, 'f', 1).toStdString() + "s";
    }
    logState("promoted", next, held);
    arm(next);
  }

  void ReplayBufferManager::abandonAll(const char *reason)
  {
    // A finished file whose completion is still queued belongs to the
    // outstanding request, and handleSaveCompleted reports it when it arrives.
    // Reporting it here too would give that save two verdicts.
    const bool completionQueued = savedEdgesSeen.load() > savedEdgesHandled;

    if (outstanding && !outstanding->foreign && !completionQueued)
    {
      reportSkipped(reason, *outstanding, false);
    }

    if (deferred)
    {
      reportSkipped(reason, *deferred, true);
    }

    outstanding.reset();
    deferred.reset();
  }

  void ReplayBufferManager::handleBufferStopped()
  {
    // OBS empties its buffer on stop. A capture whose last packet arrived is
    // still written; one still waiting will never get it.
    closeCaptures("replay-buffer-stopped", true);
    ring.clear();

    // Nothing can arm once the buffer is gone
    if (deferred)
    {
      reportSkipped("replay-buffer-stopped", *deferred, true);
      deferred.reset();
    }

    // OBS zeroes an armed save_ts on stop, but a file it has already started
    // still completes and signals, so only an unstarted request is dropped.
    if (outstanding && !isFileStarted())
    {
      if (!outstanding->foreign)
      {
        reportSkipped("replay-buffer-stopped", *outstanding, false);
      }
      else
      {
        logState("cleared", *outstanding, " reason=replay-buffer-stopped");
      }
      outstanding.reset();
    }
  }

  const char *ReplayBufferManager::armRefusalReason()
  {
    // Checked before asking for the output: the frontend API dereferences
    // OBS's output handler unchecked, and an active buffer guarantees it exists
    if (!obs_frontend_replay_buffer_active())
    {
      return "buffer-inactive";
    }

    OBSOutputAutoRelease rb(obs_frontend_get_replay_buffer_output());
    if (!rb || !obs_output_active(rb))
    {
      return "buffer-inactive";
    }

    // The video encoder is borrowed from the output, not referenced
    if (obs_encoder_paused(obs_output_get_video_encoder(rb)))
    {
      return "encoder-paused";
    }

    return nullptr;
  }

  void ReplayBufferManager::reportSkipped(const char *reason, const SaveRequest &request,
                                          bool isDeferred, const std::string &extra)
  {
    reportVerdict("skipped",
                  std::string("reason=") + reason +
                      " requested=" + std::to_string(request.duration) + "s" +
                      (isDeferred ? " deferred" : "") + extra,
                  QString(), false);
  }

  bool ReplayBufferManager::isFileStarted()
  {
    return !queryLastReplay().has_value() || savedEdgesSeen.load() > savedEdgesHandled;
  }

  std::optional<std::string> ReplayBufferManager::queryLastReplay()
  {
    obs_output_t *rb = subscribedOutput.Get();
    if (!rb)
    {
      return std::string();
    }

    calldata_t cd = {0};
    const bool called = proc_handler_call(obs_output_get_proc_handler(rb), "get_last_replay", &cd);

    // get_last_replay always sets "path" (possibly to nothing) unless a mux is
    // in flight, so its absence is the signal. calldata_string() returns NULL
    // for a missing or empty key, so check both.
    const char *path = nullptr;
    const bool reported = calldata_get_string(&cd, "path", &path);
    std::optional<std::string> result;
    if (reported || !called)
    {
      // An output without the proc cannot tell us anything; treat it as idle
      // so requests are never held back forever
      result = (reported && path) ? std::string(path) : std::string();
    }
    calldata_free(&cd);

    return result;
  }

  //=============================================================================
  // OBS SIGNAL SUBSCRIPTION
  //=============================================================================

  void ReplayBufferManager::ensureSubscribed()
  {
    if (shutDown)
    {
      return;
    }

    // Saves only happen while the buffer is active, and an active buffer is
    // also what guarantees OBS's output handler exists: the frontend API
    // dereferences it unchecked, and it is missing at module load.
    if (!obs_frontend_replay_buffer_active())
    {
      return;
    }

    OBSOutputAutoRelease current(obs_frontend_get_replay_buffer_output());

    // The ring follows the current output at once: unlike the saved signal, it
    // owes the old output nothing, since a capture's packets are referenced
    // as soon as it is taken
    if (inMemoryClips && ring.attachedOutput() != current.Get())
    {
      closeCaptures("output-replaced", true);
      ring.attach(current);
    }

    if (current.Get() == subscribedOutput.Get())
    {
      return;
    }

    // The old output is still writing the outstanding request's file. Keep
    // listening to it; the swap happens once that file has been accounted for.
    if (outstanding && isFileStarted())
    {
      return;
    }

    // Disconnect BEFORE replacing the held output. Disconnect() waits for a
    // saved callback in progress, and that callback reads subscribedOutput, so
    // it must never observe the reassignment.
    savedSignal.Disconnect();
    subscribedOutput = std::move(current);

    if (subscribedOutput)
    {
      savedSignal.Connect(obs_output_get_signal_handler(subscribedOutput), "saved",
                          &ReplayBufferManager::onSavedSignal, this);
    }

    // A request armed on the old output that OBS never started can no longer
    // produce a file
    if (outstanding)
    {
      if (!outstanding->foreign)
      {
        reportSkipped("output-replaced", *outstanding, false);
      }
      outstanding.reset();
      promoteDeferred();
    }
  }

  void ReplayBufferManager::onSavedSignal(void *data, calldata_t *)
  {
    auto *self = static_cast<ReplayBufferManager *>(data);

    // Counted first: OBS has already cleared its muxing flag, so until this
    // lands the main thread would see neither a mux nor a finished file, and
    // could fold a new press into a save whose file is already written.
    self->savedEdgesSeen.fetch_add(1);

    // Read the path here, on the mux thread, the instant the file is closed.
    // OBS's own copy (obs_frontend_get_last_replay) is only updated while the
    // buffer is still active, so after a stop it would name the previous clip.
    std::string path = self->queryLastReplay().value_or(std::string());

    // Never BlockingQueuedConnection: see onSavedSignal's declaration
    QMetaObject::invokeMethod(
        self, [self, path = std::move(path)]() { self->handleSaveCompleted(path); },
        Qt::QueuedConnection);
  }

  void ReplayBufferManager::onWatchdogTick()
  {
    if (!outstanding || shutDown)
    {
      return;
    }

    ensureSubscribed();
    if (!outstanding)
    {
      return;
    }

    const uint64_t probeMs = static_cast<uint64_t>(Config::SAVE_WATCHDOG_PROBE_INTERVAL_MS);

    // A stop whose frontend event OBS suppressed. A request kept because its
    // file has started still needs watching until that file arrives.
    if (!obs_frontend_replay_buffer_active())
    {
      handleBufferStopped();
      if (outstanding)
      {
        watchdog->start(static_cast<int>(probeMs));
      }
      return;
    }

    const uint64_t now = os_gettime_ns();

    // Pausing after a save was armed does not retract it: OBS keeps save_ts and
    // fires it once packets flow again. Restart the grace period meanwhile, so
    // the save is not declared lost the moment recording resumes.
    obs_output_t *rb = subscribedOutput.Get();
    if (rb && obs_output_active(rb) && obs_encoder_paused(obs_output_get_video_encoder(rb)))
    {
      outstanding->graceStartNs = now;
      watchdog->start(Config::SAVE_WATCHDOG_GRACE_MS);
      return;
    }

    // OBS starts writing within one encoded packet of a save; until the grace
    // period is up there is nothing to check.
    const uint64_t graceNs = static_cast<uint64_t>(Config::SAVE_WATCHDOG_GRACE_MS) * 1000000ULL;
    const uint64_t sinceGraceNs = now - outstanding->graceStartNs;
    if (sinceGraceNs < graceNs)
    {
      watchdog->start(static_cast<int>((graceNs - sinceGraceNs) / 1000000ULL) + 1);
      return;
    }

    const uint64_t elapsedNs = now - outstanding->armedAtNs;
    const double elapsedSeconds = static_cast<double>(elapsedNs) / 1e9;

    if (isFileStarted())
    {
      // OBS is still writing the file. However long that takes, the request
      // stays; timing out here is exactly how issue #40 lost its trims.
      const uint64_t warnNs = static_cast<uint64_t>(Config::SAVE_MUX_STALL_WARN_MS) * 1000000ULL;
      if (!outstanding->stallWarned && elapsedNs > warnNs)
      {
        Logger::warning("Replay buffer save still being written after %.0fs; waiting for OBS to finish",
                        elapsedSeconds);
        outstanding->stallWarned = true;
      }
      watchdog->start(static_cast<int>(probeMs));
      return;
    }

    // OBS never started a file and is not writing one: the save was lost
    // (mux pipe failure, stalled encoder). Release the slot so the next
    // request is not stuck behind it.
    const SaveRequest dead = *outstanding;
    outstanding.reset();

    const std::string armed = " armed=" + QString::number(elapsedSeconds, 'f', 1).toStdString() + "s";
    if (!dead.foreign)
    {
      reportSkipped("no-mux-started", dead, false, armed);
    }
    else
    {
      logState("cleared", dead, " reason=foreign-save-never-completed" + armed);
    }

    promoteDeferred();
  }

  void ReplayBufferManager::logState(const char *transition, const SaveRequest &request,
                                     const std::string &extra)
  {
    if (request.foreign)
    {
      Logger::info("SAVE STATE: %s gen=foreign%s", transition, extra.c_str());
      return;
    }

    Logger::info("SAVE STATE: %s gen=%llu duration=%ds%s", transition,
                 static_cast<unsigned long long>(request.generation), request.duration,
                 extra.c_str());
  }

  //=============================================================================
  // IN-MEMORY CLIPS
  //=============================================================================

  std::optional<bool> ReplayBufferManager::saveFromMemory(int duration)
  {
    if (shutDown)
    {
      return false;
    }

    // The same refusals as a save through OBS: with the encoder paused or the
    // buffer inactive, no packet will arrive to end the clip
    if (const char *refusal = armRefusalReason())
    {
      reportSkipped(refusal, newRequest(duration), false);
      return false;
    }

    ensureSubscribed();

    auto fallBack = [duration](const std::string &reason) -> std::optional<bool> {
      Logger::info("SAVE MODE: obs duration=%ds reason=%s", duration, reason.c_str());
      return std::nullopt;
    };

    OBSOutputAutoRelease rb(obs_frontend_get_replay_buffer_output());
    if (!rb || ring.attachedOutput() != rb.Get())
    {
      return fallBack("ring-not-attached");
    }

    PendingCapture pending;
    std::string unsupported;
    if (!ClipWriter::describeStreams(rb, &pending.streams, &unsupported))
    {
      return fallBack(unsupported);
    }

    // Attached after the buffer started, the ring holds less than OBS until it
    // has filled once
    if (!ring.covers(duration))
    {
      return fallBack("ring-not-filled");
    }

    pending.duration = duration;
    pending.generation = nextGeneration++;
    pending.name = customNameAtPress(filenameTemplate, titleFallback);
    pending.captureId = ring.beginCapture(static_cast<int64_t>(os_gettime_ns() / 1000));

    Logger::info("SAVE STATE: capturing gen=%llu duration=%ds",
                 static_cast<unsigned long long>(pending.generation), duration);
    captures.push_back(std::move(pending));
    return true;
  }

  void ReplayBufferManager::completeCapture(uint64_t captureId)
  {
    auto it = std::find_if(captures.begin(), captures.end(),
                           [captureId](const PendingCapture &c) { return c.captureId == captureId; });
    if (it == captures.end() || shutDown)
    {
      // Already closed, and reported, by a stop or an output swap
      return;
    }

    PendingCapture pending = std::move(*it);
    captures.erase(it);

    const std::string requested = " requested=" + std::to_string(pending.duration) + "s";
    auto fail = [&](const std::string &reason) {
      reportVerdict("failed", "mode=memory reason=" + reason + requested,
                    QString(obs_module_text("StatusClipFailed")).arg(QString::fromStdString(reason)),
                    true);
    };

    CaptureResult capture = ring.takeCapture(captureId, pending.duration);
    if (!capture.success)
    {
      fail(capture.reason);
      return;
    }

    obs_output_t *output = ring.attachedOutput();
    const std::string path = output ? ClipWriter::generatePath(output) : std::string();
    if (path.empty())
    {
      fail("no-output-path");
      return;
    }

    Logger::info("SAVE STATE: captured gen=%llu duration=%ds clip=%.1fs buffered=%.1fs packets=%zu",
                 static_cast<unsigned long long>(pending.generation), pending.duration,
                 capture.clipSeconds, capture.bufferedSeconds, capture.packets.packets.size());

    ClipJob job;
    job.packets = std::move(capture.packets);
    job.streams = std::move(pending.streams);
    job.finalPath = reserveUniquePath(renamedPath(getTrimmedOutputPath(path), pending.name));
    job.duration = pending.duration;
    job.clipSeconds = capture.clipSeconds;
    job.bufferedSeconds = capture.bufferedSeconds;
    job.generation = pending.generation;

    {
      std::lock_guard<std::mutex> lock(jobMutex);
      jobQueue.emplace_back(std::move(job));
    }
    jobCv.notify_one();
  }

  void ReplayBufferManager::closeCaptures(const char *reason, bool completeReady)
  {
    std::vector<uint64_t> ids;
    ids.reserve(captures.size());
    for (const PendingCapture &pending : captures)
    {
      ids.push_back(pending.captureId);
    }

    for (uint64_t id : ids)
    {
      if (completeReady && ring.isCaptureReady(id))
      {
        completeCapture(id);
        continue;
      }

      auto it = std::find_if(captures.begin(), captures.end(),
                             [id](const PendingCapture &c) { return c.captureId == id; });
      if (it == captures.end())
      {
        continue;
      }

      reportVerdict("skipped",
                    std::string("mode=memory reason=") + reason +
                        " requested=" + std::to_string(it->duration) + "s",
                    QString(), false);
      ring.cancelCapture(id);
      captures.erase(it);
    }
  }

  //=============================================================================
  // SAVE COMPLETION
  //=============================================================================

  void ReplayBufferManager::handleSaveCompleted(const std::string &savedPath)
  {
    savedEdgesHandled++;

    if (shutDown)
    {
      reportVerdict("skipped", "reason=shutdown file=" + quoted(savedPath), QString(), false);
      return;
    }

    // A foreign placeholder is resolved like no request at all: the file is
    // not ours, but a deferred request may now be issued.
    const std::optional<SaveRequest> completed = outstanding;
    outstanding.reset();

    if (!completed || completed->foreign)
    {
      // OBS's own Save Replay hotkey, the tray item and obs-websocket all reach
      // here. Those saves are not ours to trim, but saying so explicitly is what
      // turns "my clip wasn't trimmed" into an answerable question.
      reportVerdict("skipped",
                    "reason=no-pending-request file=" + quoted(savedPath),
                    QString(), false);
    }
    else
    {
      dispatchCompletion(*completed, savedPath);
    }

    // Only once this file is fully accounted for
    promoteDeferred();
  }

  void ReplayBufferManager::dispatchCompletion(const SaveRequest &request, const std::string &savedPath)
  {
    if (request.duration <= 0)
    {
      reportVerdict("skipped",
                    "reason=save-full-buffer file=" + quoted(savedPath),
                    QString(), false);
      return;
    }

    if (savedPath.empty())
    {
      reportVerdict("failed",
                    "reason=no-saved-path requested=" + std::to_string(request.duration) + "s",
                    QString(obs_module_text("StatusTrimFailed")).arg("no saved path"),
                    true);
      return;
    }

    // AutoRemux runs against this same file as soon as OBS handles the saved
    // signal, so note it up front when a trim later loses a race for the file.
    if (config_t *profile = obs_frontend_get_profile_config())
    {
      if (config_get_bool(profile, "Video", "AutoRemux"))
      {
        Logger::warning("OBS automatic remuxing is enabled; it competes with trimming "
                        "for the same file and can delay or block it");
      }
    }

    // OBS writes the buffer as it stood when the save was issued, so a request
    // that was held back has its press that far before the end of the file.
    // A request issued at once has exactly 0 and keeps the last N seconds.
    const double endOffsetSeconds = static_cast<double>(request.heldNs) / 1e9;

    TrimJob job{savedPath, request.duration, endOffsetSeconds, request.name};

    // Shutdown cannot interleave here: handleSaveCompleted returns once
    // shutDown is set, and stopping is only set after that, on this thread.
    {
      std::lock_guard<std::mutex> lock(jobMutex);
      jobQueue.emplace_back(std::move(job));
    }
    jobCv.notify_one();
  }

  //=============================================================================
  // TRIMMING
  //=============================================================================

  void ReplayBufferManager::workerLoop()
  {
    for (;;)
    {
      Job job;

      {
        std::unique_lock<std::mutex> lock(jobMutex);
        jobCv.wait(lock, [this]() { return stopping || !jobQueue.empty(); });

        if (stopping)
        {
          if (!jobQueue.empty())
          {
            Logger::warning("Abandoning %zu queued trim(s) or clip(s) during shutdown; "
                            "trimmed clips keep their full length, clips from memory are not written",
                            jobQueue.size());
            jobQueue.clear();
          }
          return;
        }

        job = std::move(jobQueue.front());
        jobQueue.pop_front();
      }

      if (const auto *trim = std::get_if<TrimJob>(&job))
      {
        processTrimJob(*trim);
      }
      else
      {
        processClipJob(std::get<ClipJob>(job));
      }
    }
  }

  void ReplayBufferManager::processTrimJob(const TrimJob &job)
  {
    const auto startedAt = std::chrono::steady_clock::now();

    const std::string partialPath = getPartialOutputPath(job.sourcePath);
    std::string finalPath = renamedPath(getTrimmedOutputPath(job.sourcePath), job.name);
    // A custom name can be the original's own; the clip then replaces it.
    // Any other name is reserved like a clip from memory, so a trim never
    // replaces one, or a clip from memory written the same second, that took
    // this name first
    if (finalPath != job.sourcePath)
    {
      finalPath = reserveUniquePath(finalPath);
    }
    const ScopeExit release{[this, &finalPath]() { releasePath(finalPath); }};
    const std::string requested = std::to_string(job.duration) + "s";

    auto elapsedSeconds = [&startedAt]() {
      return std::chrono::duration<double>(std::chrono::steady_clock::now() - startedAt).count();
    };

    auto fail = [&](const std::string &reason, const std::string &detail) {
      removeFileWithRetry(partialPath);

      std::string line = "reason=" + reason;
      if (!detail.empty())
      {
        line += " detail=" + quoted(detail);
      }
      line += " file=" + quoted(job.sourcePath) +
              " requested=" + requested +
              " elapsed=" + QString::number(elapsedSeconds(), 'f', 1).toStdString() + "s" +
              " original-kept";

      reportVerdict("failed", line,
                    QString(obs_module_text("StatusTrimFailed"))
                        .arg(QString::fromStdString(reason)),
                    true);
    };

    Logger::info("Trimming replay buffer save to %d seconds", job.duration);

    // A partial left by an earlier crash would otherwise fail the rename
    if (os_file_exists(partialPath.c_str()))
    {
      Logger::warning("Removing leftover partial file: %s", partialPath.c_str());
      removeFileWithRetry(partialPath);
    }

    const TrimResult trim = VideoTrimmer::trimToWindow(job.sourcePath, partialPath, job.duration,
                                                       job.endOffsetSeconds);
    if (!trim.success)
    {
      fail(trim.reason, trim.detail);
      return;
    }

    // Confirm the file on disk is the length that was asked for. Without this a
    // cut point that collapsed toward the start of the buffer would be reported
    // as a success and the full-length original deleted in its favour.
    double actualDuration = 0.0;
    std::string verifyReason;
    if (!verifyTrimmedOutput(partialPath, job.duration, trim.endAt,
                             &actualDuration, &verifyReason))
    {
      Logger::error("Trimmed output failed verification (%s): %.2fs from a %.2fs source, "
                    "cut at %.2fs",
                    verifyReason.c_str(), actualDuration, trim.sourceDuration, trim.cutAt);
      fail(verifyReason, "measured " + QString::number(actualDuration, 'f', 1).toStdString() + "s");
      return;
    }

    // Only now is the trim allowed to take the final name, so nothing watching
    // the recordings folder ever sees a half-written clip.
    bool replacedOriginal = false;
    if (finalPath == job.sourcePath)
    {
      replacedOriginal = replaceFileWithRetry(partialPath, finalPath);
      if (!replacedOriginal)
      {
        // Something still has the original open; keep the clip under a number
        finalPath = reserveUniquePath(finalPath);
      }
    }
    if (!replacedOriginal && os_rename(partialPath.c_str(), finalPath.c_str()) != 0)
    {
      fail("rename-failed", "could not rename to " + finalPath);
      return;
    }
    emit clipFinished(QString::fromStdString(finalPath));

    std::string line = "file=" + quoted(finalPath) +
                       " requested=" + requested +
                       " actual=" + QString::number(actualDuration, 'f', 1).toStdString() + "s" +
                       " source=" + QString::number(trim.sourceDuration, 'f', 1).toStdString() + "s" +
                       " cut_at=" + QString::number(trim.cutAt, 'f', 1).toStdString() + "s";

    // Only a held save ends before the end of its file; say where, so the log
    // shows the clip was pulled back to the press
    if (job.endOffsetSeconds > 0.0)
    {
      line += " end_at=" + QString::number(trim.endAt, 'f', 1).toStdString() + "s" +
              " end_offset=" + QString::number(job.endOffsetSeconds, 'f', 1).toStdString() + "s";
    }

    if (!replacedOriginal && !removeFileWithRetry(job.sourcePath))
    {
      // The clip is correct, but the untrimmed original is still sitting next to
      // it and the user will notice. Say so rather than reporting a clean success.
      Logger::warning("Could not delete the original file: %s", job.sourcePath.c_str());
      line += " original-not-deleted=" + quoted(job.sourcePath);
    }

    line += " elapsed=" + QString::number(elapsedSeconds(), 'f', 1).toStdString() + "s";

    reportVerdict("ok", line,
                  QString(obs_module_text("StatusTrimSuccess"))
                      .arg(formatDurationValue(job.duration)),
                  false);
  }

  void ReplayBufferManager::processClipJob(const ClipJob &job)
  {
    const auto startedAt = std::chrono::steady_clock::now();

    const std::string partialPath = getPartialOutputPath(job.finalPath);
    const std::string requested = std::to_string(job.duration) + "s";

    auto elapsedSeconds = [&startedAt]() {
      return std::chrono::duration<double>(std::chrono::steady_clock::now() - startedAt).count();
    };

    // Release the name on every way out, once the file has taken it or never will
    const ScopeExit release{[this, &job]() { releasePath(job.finalPath); }};

    auto fail = [&](const std::string &reason, const std::string &detail) {
      removeFileWithRetry(partialPath);

      std::string line = "mode=memory reason=" + reason;
      if (!detail.empty())
      {
        line += " detail=" + quoted(detail);
      }
      line += " file=" + quoted(job.finalPath) +
              " requested=" + requested +
              " elapsed=" + QString::number(elapsedSeconds(), 'f', 1).toStdString() + "s";

      reportVerdict("failed", line,
                    QString(obs_module_text("StatusClipFailed"))
                        .arg(QString::fromStdString(reason)),
                    true);
    };

    Logger::info("Writing %d second clip from memory", job.duration);

    if (os_file_exists(partialPath.c_str()))
    {
      Logger::warning("Removing leftover partial file: %s", partialPath.c_str());
      removeFileWithRetry(partialPath);
    }

    const ClipWriteResult write = ClipWriter::write(partialPath, job.streams, job.packets.packets);
    if (!write.success)
    {
      fail(write.reason, write.detail);
      return;
    }

    double actualDuration = 0.0;
    std::string verifyReason;
    if (!verifyTrimmedOutput(partialPath, job.duration, job.bufferedSeconds,
                             &actualDuration, &verifyReason))
    {
      Logger::error("Clip from memory failed verification (%s): %.2fs written, %.2fs captured",
                    verifyReason.c_str(), actualDuration, job.clipSeconds);
      fail(verifyReason, "measured " + QString::number(actualDuration, 'f', 1).toStdString() + "s");
      return;
    }

    if (os_rename(partialPath.c_str(), job.finalPath.c_str()) != 0)
    {
      fail("rename-failed", "could not rename to " + job.finalPath);
      return;
    }
    emit clipFinished(QString::fromStdString(job.finalPath));

    reportVerdict("ok",
                  "mode=memory file=" + quoted(job.finalPath) +
                      " requested=" + requested +
                      " actual=" + QString::number(actualDuration, 'f', 1).toStdString() + "s" +
                      " buffered=" + QString::number(job.bufferedSeconds, 'f', 1).toStdString() + "s" +
                      " packets=" + std::to_string(write.packetsWritten) +
                      " elapsed=" + QString::number(elapsedSeconds(), 'f', 1).toStdString() + "s",
                  QString(obs_module_text("StatusTrimSuccess"))
                      .arg(formatDurationValue(job.duration)),
                  false);
  }

  bool ReplayBufferManager::verifyTrimmedOutput(const std::string &outputPath, int duration,
                                                double availableSeconds, double *actualDuration,
                                                std::string *reason)
  {
    auto check = [&](bool probe) {
      const double actual = VideoTrimmer::getDuration(outputPath, probe);
      *actualDuration = actual;

      if (actual <= 0.0)
      {
        *reason = "output-unreadable";
        return false;
      }

      // A buffer holding less than the requested duration before the clip's end
      // legitimately yields a shorter clip, so measure against whichever is smaller.
      const double expected = (availableSeconds > 0.0)
                                  ? std::min(static_cast<double>(duration), availableSeconds)
                                  : static_cast<double>(duration);

      if (actual < expected * Config::TRIM_MIN_DURATION_RATIO)
      {
        *reason = "output-too-short";
        return false;
      }

      // Keyframe alignment only ever makes a clip longer, and by at most one GOP,
      // so the bar here is deliberately generous. Tripping it means the cut point
      // collapsed and the "trim" is effectively a copy of the whole buffer.
      if (actual > expected * Config::TRIM_MAX_DURATION_RATIO &&
          actual > expected + Config::TRIM_MAX_DURATION_SLACK_SECONDS)
      {
        *reason = "output-too-long";
        return false;
      }
      return true;
    };

    // The header is enough to accept a clip. A container that doesn't state its
    // whole length there only fails once its streams have been probed.
    return check(false) || check(true);
  }

  //=============================================================================
  // HELPER METHODS
  //=============================================================================

  std::string ReplayBufferManager::getTrimmedOutputPath(const std::string &sourcePath)
  {
    std::string stem;
    std::string extension;
    splitExtension(sourcePath, &stem, &extension);
    return stem + Config::TRIM_OUTPUT_SUFFIX + extension;
  }

  std::string ReplayBufferManager::getPartialOutputPath(const std::string &sourcePath)
  {
    std::string stem;
    std::string extension;
    splitExtension(sourcePath, &stem, &extension);
    // Keep the original extension last so libavformat still picks the right muxer
    return stem + Config::TRIM_PARTIAL_SUFFIX + extension;
  }

  bool ReplayBufferManager::removeFileWithRetry(const std::string &path)
  {
    if (!os_file_exists(path.c_str()))
    {
      return true;
    }

    int delayMs = Config::TRIM_UNLINK_RETRY_DELAY_MS;

    for (int attempt = 1; attempt <= Config::TRIM_UNLINK_RETRY_COUNT; attempt++)
    {
      if (os_unlink(path.c_str()) == 0 || !os_file_exists(path.c_str()))
      {
        return true;
      }

      if (attempt < Config::TRIM_UNLINK_RETRY_COUNT)
      {
        os_sleep_ms(delayMs);
        delayMs *= 2;
      }
    }

    return !os_file_exists(path.c_str());
  }

  bool ReplayBufferManager::replaceFileWithRetry(const std::string &from, const std::string &to)
  {
    int delayMs = Config::TRIM_UNLINK_RETRY_DELAY_MS;

    for (int attempt = 1; attempt <= Config::TRIM_UNLINK_RETRY_COUNT; attempt++)
    {
      if (os_rename(from.c_str(), to.c_str()) == 0)
      {
        return true;
      }

      if (attempt < Config::TRIM_UNLINK_RETRY_COUNT)
      {
        os_sleep_ms(delayMs);
        delayMs *= 2;
      }
    }

    return false;
  }

  std::string ReplayBufferManager::reserveUniquePath(const std::string &path)
  {
    std::string stem;
    std::string extension;
    splitExtension(path, &stem, &extension);

    for (int number = 1;; number++)
    {
      const std::string candidate =
          number == 1 ? path : stem + "_" + std::to_string(number) + extension;

      // The disk is checked under the lock too: a clip takes its name on disk
      // before it releases the reservation, so a name is always seen as one or
      // the other, never as free in between
      std::lock_guard<std::mutex> lock(jobMutex);
      if (!os_file_exists(candidate.c_str()) && reservedPaths.insert(candidate).second)
      {
        return candidate;
      }
    }
  }

  void ReplayBufferManager::releasePath(const std::string &path)
  {
    std::lock_guard<std::mutex> lock(jobMutex);
    reservedPaths.erase(path);
  }

  void ReplayBufferManager::reportVerdict(const char *outcome, const std::string &detail,
                                          const QString &statusMessage, bool isFailure)
  {
    if (isFailure)
    {
      Logger::error("TRIM VERDICT: %s %s", outcome, detail.c_str());
    }
    else
    {
      Logger::info("TRIM VERDICT: %s %s", outcome, detail.c_str());
    }

    if (!statusMessage.isEmpty())
    {
      StatusReporter::showMessage(statusMessage,
                                  isFailure ? StatusReporter::FAILURE_TIMEOUT_MS
                                            : StatusReporter::DEFAULT_TIMEOUT_MS);
    }
  }

} // namespace ReplayBufferPro
