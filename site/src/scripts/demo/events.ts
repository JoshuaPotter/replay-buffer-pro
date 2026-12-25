/**
 * Events the dock demo dispatches from `[data-demo]`, for the graphics around it.
 * All of them bubble.
 */
export interface DemoPressDetail {
  /** The save button or gear that was activated */
  key: HTMLElement;
}
export interface DemoSaveDetail {
  key: HTMLElement;
  /** Seconds the button asked for; the whole buffer for Save Replay Buffer */
  seconds: number;
  /** Seconds the buffer held at the press */
  held: number;
  /** Milliseconds until the file is written */
  delay: number;
}
export interface DemoSavedDetail {
  chip: HTMLElement;
  /** Length of the saved clip */
  seconds: number;
}
export interface DemoRefusedDetail {
  key: HTMLElement;
}

export interface DemoEventMap {
  'demo:press': CustomEvent<DemoPressDetail>;
  'demo:save': CustomEvent<DemoSaveDetail>;
  'demo:saved': CustomEvent<DemoSavedDetail>;
  'demo:refused': CustomEvent<DemoRefusedDetail>;
  'demo:layout': CustomEvent<null>;
}

export function createEmitter(stage: HTMLElement) {
  let layoutFrame = 0;
  const emit = <K extends keyof DemoEventMap>(name: K, detail: DemoEventMap[K]['detail']) => {
    stage.dispatchEvent(new CustomEvent(name, { bubbles: true, detail }));
  };
  return {
    emit,
    /** At most once per animation frame, however often something moves */
    layout() {
      layoutFrame ||= requestAnimationFrame(() => {
        layoutFrame = 0;
        emit('demo:layout', null);
      });
    },
  };
}
export type DemoEmitter = ReturnType<typeof createEmitter>;
