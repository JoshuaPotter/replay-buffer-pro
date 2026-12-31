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

/** The buffer length the demo starts with, long enough for every default button */
export const START_BUFFER_LENGTH = 2700;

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
  buttonCount: '1 to 12, shown 3 per row in the dock.',
  removedButtons: 'Removed buttons keep their hotkeys if you add them back.',
  filenameFormat: 'Tokens are filled in when you save a clip.',
  checkNote: 'Nothing is checked or downloaded until you click.',
  memorySupported: 'Works with your current recording settings.',
  wrongCase: (token: string) => `Tokens are case-sensitive. Write ${token} in capitals.`,
  defaultTitle: 'What %TITLE says when there is no window title, such as with a display capture.',
  defaultTitleUnused: 'Not used, because the format has no %TITLE.',
  check: 'Check for updates',
  checking: 'Checking…',
  upToDate: 'You have the latest version.',
};
