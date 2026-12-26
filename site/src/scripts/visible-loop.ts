import { frameLoop } from 'vgpu';
import type { Frame, FrameLoopHandle, Gpu } from 'vgpu';

export interface Step {
  fps: number; // frame rate cap, passed to frameLoop
  floor?: number; // slowest acceptable rate, in frames per second
  enter?: () => void; // called when the loop moves to this step
}

// Length of one measurement window in ms. The first window after each start is discarded (warm-up),
// and a step is too slow after two consecutive windows below its floor.
const WINDOW = 500;

// Runs `render` only while `canvas` is on screen and the tab is visible. With several steps it
// moves down the list when the device can't hold a step's floor, and never moves back up.
export function visibleLoop(
  gpu: Gpu,
  canvas: HTMLCanvasElement,
  render: (f: Frame) => void,
  steps: Step[] = [{ fps: 30 }],
): void {
  let loop: FrameLoopHandle | undefined;
  let onScreen = false;
  let index = 0;
  let windowStart: number | undefined;
  let frames = 0;
  let warmUp = true;
  let slow = 0;

  const measure = (): void => {
    const now = performance.now();
    windowStart ??= now;
    frames++;
    if (now - windowStart < WINDOW) return;
    const rate = (frames * 1000) / (now - windowStart);
    windowStart = now;
    frames = 0;
    // Warm-up covers shader compile, scroll-in and fades.
    if (warmUp) {
      warmUp = false;
      return;
    }
    const floor = steps[index].floor;
    slow = floor !== undefined && rate < floor ? slow + 1 : 0;
    if (slow >= 2 && index + 1 < steps.length) {
      // Still inside the vgpu frame here, so switch once the tick has submitted.
      const from = loop;
      queueMicrotask(() => advance(from));
    }
  };

  const start = () => {
    windowStart = undefined;
    frames = 0;
    warmUp = true;
    slow = 0;
    // Only a step that can still change measures.
    const measuring = index + 1 < steps.length;
    loop = frameLoop(gpu, measuring ? (f: Frame) => { render(f); measure(); } : render, {
      fps: steps[index].fps,
    });
  };

  // Ignores a switch armed by a loop that has since stopped or switched.
  const advance = (from: FrameLoopHandle | undefined) => {
    if (!from || loop !== from) return;
    loop.stop();
    index++;
    steps[index].enter?.();
    start();
  };

  const update = () => {
    const run = onScreen && document.visibilityState === 'visible';
    if (run && !loop) start();
    if (!run && loop) {
      loop.stop();
      loop = undefined;
    }
  };
  const observer = new IntersectionObserver((entries) => {
    onScreen = entries[entries.length - 1].isIntersecting; // a busy page can deliver several at once
    update();
  });
  observer.observe(canvas);
  document.addEventListener('visibilitychange', update);

  void gpu.lost.then(() => {
    observer.disconnect();
    document.removeEventListener('visibilitychange', update);
    loop = undefined;
  });
}
