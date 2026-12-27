/**
 * Data for the homepage dock demo (components/PluginDemo.astro and PluginProperties.astro).
 * Defaults mirror src/config/config.hpp and the strings data/locale/en-US.ini.
 */

/**
 * Every save button slot, matching Config::SAVE_BUTTON_DEFAULTS. The first
 * DEFAULT_BUTTON_COUNT are the default buttons; the rest are what a button starts
 * at when the properties window raises the count.
 */
export const saveButtonSlots = [
  { seconds: 15, label: 'Last 15 Seconds' },
  { seconds: 30, label: 'Last 30 Seconds' },
  { seconds: 60, label: 'Last 1 Minute' },
  { seconds: 300, label: 'Last 5 Minutes' },
  { seconds: 900, label: 'Last 15 Minutes' },
  { seconds: 1800, label: 'Last 30 Minutes' },
  { seconds: 180, label: 'Last 3 Minutes' },
  { seconds: 600, label: 'Last 10 Minutes' },
  { seconds: 3600, label: 'Last 1 Hour' },
  { seconds: 7200, label: 'Last 2 Hours' },
  { seconds: 10800, label: 'Last 3 Hours' },
  { seconds: 21600, label: 'Last 6 Hours' },
];

/** Buttons a new install shows, Config::DEFAULT_SAVE_BUTTON_COUNT in the plugin */
export const DEFAULT_BUTTON_COUNT = 6;

/** The homepage dock demo's default save buttons */
export const clipButtons = saveButtonSlots.slice(0, DEFAULT_BUTTON_COUNT);

export const MAX_BUFFER_LENGTH = 21600;
export const MAX_LABEL_LENGTH = 40;
export const TRIMMED_SUFFIX = '_trimmed';
export const DEFAULT_FILENAME_TEMPLATE = '%TITLE %CCYY-%MM-%DD %hh-%mm-%ss';
export const DEFAULT_TITLE_FALLBACK = '%CAPTURE_SOURCE';

/** The simulated buffer starts already running, with this length and this much held. */
export const START_BUFFER_LENGTH = 2700;
export const START_HELD_SECONDS = 18 * 60 + 24;

/** The media sources in the simulated scene collection, which clips can load into. */
export const MEDIA_SOURCES = ['Instant Replay', 'Highlights'];

/** The program the simulated OBS is capturing. */
export const DEMO_PROGRAM = {
  title: 'Hades II',
  executable: 'Hades2.exe',
  captureSource: 'Game Capture',
  scene: 'Gameplay',
};

export const messages = {
  warning: 'Warning',
  error: 'Error',
  bufferActive: 'The replay buffer is currently active. Please stop the replay buffer first.',
  bufferNotActive: 'The replay buffer is not currently active. Please start the replay buffer first.',
  cannotSaveSegment: (seconds: number, length: number) =>
    `Cannot save last ${seconds} seconds - the replay buffer is only ${length} seconds long. Please increase buffer length or choose a shorter duration.`,
  trimSuccess: (duration: string) => `Replay Buffer Pro: saved last ${duration}`,
  replaySaved: 'Replay buffer saved',
  memorySupported: 'Works with your current recording settings.',
  memoryUnknown: 'Works with MKV, MP4 and MOV recordings. Clips in other formats still save through OBS.',
  wrongCase: (token: string) => `Tokens are case-sensitive. Write ${token} in capitals.`,
  defaultTitle: 'What %TITLE says when there is no window title, such as with a display capture.',
  defaultTitleUnused: 'Not used, because the format has no %TITLE.',
  checking: 'Checking…',
  upToDate: 'You have the latest version.',
};
