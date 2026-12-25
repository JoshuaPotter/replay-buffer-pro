import { frameLoop } from 'vgpu';
import type { Frame, FrameLoopHandle, Gpu } from 'vgpu';

// Runs `render` at 30 fps only while `canvas` is on screen and the tab is visible.
export function visibleLoop(gpu: Gpu, canvas: HTMLCanvasElement, render: (f: Frame) => void): void {
  let loop: FrameLoopHandle | undefined;
  let onScreen = false;
  const update = () => {
    const run = onScreen && document.visibilityState === 'visible';
    if (run && !loop) loop = frameLoop(gpu, render, { fps: 30 });
    if (!run && loop) {
      loop.stop();
      loop = undefined;
    }
  };
  const observer = new IntersectionObserver(([entry]) => {
    onScreen = entry.isIntersecting;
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
