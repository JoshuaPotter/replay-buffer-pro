import { clock, effect, frame, sampler, surface, target as offscreen } from 'vgpu';
import type { Frame } from 'vgpu';
import { heroGpu } from './hero-gpu';
import lightShader from './release-pill-light.wgsl';
import pillShader from './release-pill.wgsl';
import { visibleLoop } from './visible-loop';

const LIGHT_TEXEL = 2; // CSS px per texel of the light pass

// The lamp's scale (its em) next to the button's height. The footer's letters are 0.72em tall, so
// this gives the lamp the size next to the button that it has there next to a letter.
const LAMP_EM = 1 / 0.72;
// How near the button the mouse has to be for the lamp to follow it, in em. Beyond, the glass would go dark.
const NEAR = 1.5;

// Draws the hero's release button in the glass of the footer's wordmark, with the same unseen lamp
// scaled down to it. The canvas lies behind the label and reaches past the button, for the rays.
export async function initReleasePill(pill: HTMLElement, canvas: HTMLCanvasElement): Promise<void> {
  let gpu;
  try {
    gpu = await heroGpu();
  } catch {
    return;
  }

  const target = surface(gpu, canvas, { autoResize: false, clearColor: [0, 0, 0, 0] });
  const lightMap = offscreen(gpu, { size: [1, 1], format: 'rg16float', label: 'release-pill-light' });
  const linear = sampler(gpu, { minFilter: 'linear', magFilter: 'linear' });
  const params = { size: [1, 1], pill: [0, 0, 1, 1], lamp: [0, 0], em: 1, page: [0, 0], time: 0, dpr: 1 };
  const light = effect(gpu, lightShader, { label: 'release-pill-light', set: { params } });
  const glass = effect(gpu, pillShader, { label: 'release-pill', set: { params, linear, lightMap } });
  await Promise.all([light.compile(lightMap), glass.compile(target)]);

  // The button's box in the canvas and the canvas's device pixels per CSS px, as last fitted.
  let left = 0;
  let top = 0;
  let width = 0;
  let height = 0;
  let dpr = 0;
  let maxDpr = 2;
  let stale = true; // set when the button may have changed size
  let lightTime = -Infinity; // when the light was last drawn
  let glassTime = -Infinity; // and the glass
  const fit = () => {
    const ratio = Math.min(Math.max(devicePixelRatio, 1), maxDpr);
    if (!stale && ratio === dpr) return;
    stale = false;
    const box = canvas.getBoundingClientRect();
    const button = pill.getBoundingClientRect();
    [left, top, width, height] = [button.left - box.left, button.top - box.top, button.width, button.height];
    dpr = ratio;
    target.resize([Math.round(box.width * ratio), Math.round(box.height * ratio)]);
    lightMap.resize([Math.ceil(box.width / LIGHT_TEXEL), Math.ceil(box.height / LIGHT_TEXEL)]);
    const params = {
      size: [box.width, box.height],
      pill: [left, top, width, height],
      em: height * LAMP_EM,
      page: [box.left + scrollX, box.top + scrollY],
      dpr: ratio,
    };
    light.set({ params });
    glass.set({ params });
    lightTime = glassTime = -Infinity;
  };

  // Lamp position across the button, 0..1 each way, resting where the footer's does.
  const rest = { x: 0.78, y: 0.68 };
  const lamp = { ...rest };
  let mouse: { x: number; y: number } | undefined; // in the viewport

  const draw = (f: Frame, t: number) => {
    const at = [left + lamp.x * width, top + lamp.y * height];
    glassTime = t;
    // The rays are soft and the clouds slow, so about 30 updates a second are enough.
    if (t - lightTime > 0.025) {
      lightTime = t;
      light.set({ params: { lamp: at, time: t } });
      f.pass(lightMap, light);
    }
    glass.set({ params: { lamp: at, time: t } });
    f.pass(target, glass);
  };

  const ready = () => requestAnimationFrame(() => pill.classList.add('is-glass'));
  void gpu.lost.then(() => pill.classList.remove('is-glass'));

  // Reduced motion: one still frame with the lamp at rest, redrawn on resize.
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) {
    new ResizeObserver(() => frame(gpu, (f) => {
      stale = true;
      fit();
      lightTime = -Infinity;
      draw(f, 2.5);
    })).observe(pill);
    ready();
    return;
  }

  new ResizeObserver(() => { stale = true; }).observe(pill);
  addEventListener('resize', () => { stale = true; }); // the button may move on the page
  document.addEventListener('pointermove', (e) => {
    mouse = e.pointerType === 'mouse' ? { x: e.clientX, y: e.clientY } : undefined;
  }, { passive: true });
  document.documentElement.addEventListener('pointerleave', () => { mouse = undefined; });

  // The mouse across the button, while it is near.
  const pointer = () => {
    if (!mouse) return undefined;
    const box = pill.getBoundingClientRect();
    const x = mouse.x - box.left;
    const y = mouse.y - box.top;
    const away = Math.hypot(Math.max(-x, 0, x - box.width), Math.max(-y, 0, y - box.height));
    return away < NEAR * LAMP_EM * height ? { x: x / box.width, y: y / box.height } : undefined;
  };

  const lowerDpr = () => { maxDpr = 1; };
  const time = clock(gpu);
  let last = 0;
  visibleLoop(gpu, canvas, (f: Frame) => {
    fit();
    const t = time.time;
    const near = pointer();
    // Every tick while the lamp follows the mouse. Left alone it drifts slowly, so 30 fps do.
    if (!near && t - glassTime < 0.03) return;
    const dt = Math.min(t - last, 0.1);
    last = t;
    const goal = near ?? { x: rest.x + Math.sin(t * 0.31) * 0.12, y: rest.y + Math.sin(t * 0.43) * 0.08 };
    const ease = 1 - Math.exp(-dt * (near ? 3.5 : 1.2));
    lamp.x += (goal.x - lamp.x) * ease;
    lamp.y += (goal.y - lamp.y) * ease;
    draw(f, t);
  }, [{ fps: 100, floor: 55 }, { fps: 38, enter: lowerDpr }]);
  ready();
}
