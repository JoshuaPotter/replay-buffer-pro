import { clock, effect, frame, sampler, surface, target as offscreen } from 'vgpu';
import type { Frame } from 'vgpu';
import { heroGpu } from './hero-gpu';
import { heroReady } from './hero-reveal';
import cloudShader from './release-pill-clouds.wgsl';
import lightShader from './release-pill-light.wgsl';
import pillShader from './release-pill.wgsl';
import { visibleLoop } from './visible-loop';

const CLOUD_TEXEL = 10; // CSS px per texel of the clouds pass, so few that they blur into a glow
const LIGHT_TEXEL = 3; // and of the rays' pass

// The lamp's scale (its em) next to the button's height, so its light suits the small button. The rest
// of the glass is sized by it.
const LAMP_EM = 2;
// How near the button the mouse has to be for the lamp to take it up, and how far for it to let go, in em.
const TAKE = 0.75;
const LEAVE = 1;

// Draws the hero's release button as a panel of frosted glass, with an unseen lamp scaled down to it
// that follows the mouse. The canvas lies behind the label and reaches past the button, for the rays
// off its outline.
export async function initReleasePill(pill: HTMLElement, canvas: HTMLCanvasElement): Promise<void> {
  let gpu;
  try {
    gpu = await heroGpu();
  } catch {
    heroReady(canvas);
    return;
  }

  const target = surface(gpu, canvas, { autoResize: false, clearColor: [0, 0, 0, 0] });
  const cloudMap = offscreen(gpu, { size: [1, 1], format: 'r16float', label: 'release-pill-clouds' });
  const lightMap = offscreen(gpu, { size: [1, 1], format: 'r16float', label: 'release-pill-light' });
  const linear = sampler(gpu, { minFilter: 'linear', magFilter: 'linear' });
  const params = { size: [1, 1], pill: [0, 0, 1, 1], lamp: [0, 0], em: 1, page: [0, 0], time: 0, dpr: 1, hover: 0 };
  const sky = effect(gpu, cloudShader, { label: 'release-pill-clouds', set: { params } });
  const beams = effect(gpu, lightShader, { label: 'release-pill-light', set: { params } });
  const glass = effect(gpu, pillShader, { label: 'release-pill', set: { params, linear, cloudMap, lightMap } });
  await Promise.all([sky.compile(cloudMap), beams.compile(lightMap), glass.compile(target)]);

  // The button's box in the canvas and the canvas's device pixels per CSS px, as last fitted.
  let left = 0;
  let top = 0;
  let width = 0;
  let height = 0;
  let dpr = 0;
  let maxDpr = 2;
  let stale = true; // set when the button may have changed size
  let cloudTime = -Infinity; // when the clouds were last drawn
  let glassTime = -Infinity; // and the glass
  let lit = { x: Infinity, y: Infinity }; // where the lamp was when the rays were
  const fit = () => {
    const ratio = Math.min(Math.max(devicePixelRatio, 1), maxDpr);
    if (!stale && ratio === dpr) return;
    stale = false;
    const box = canvas.getBoundingClientRect();
    const button = pill.getBoundingClientRect();
    [left, top, width, height] = [button.left - box.left, button.top - box.top, button.width, button.height];
    dpr = ratio;
    target.resize([Math.round(box.width * ratio), Math.round(box.height * ratio)]);
    cloudMap.resize([Math.ceil(box.width / CLOUD_TEXEL), Math.ceil(box.height / CLOUD_TEXEL)]);
    lightMap.resize([Math.ceil(box.width / LIGHT_TEXEL), Math.ceil(box.height / LIGHT_TEXEL)]);
    const params = {
      size: [box.width, box.height],
      pill: [left, top, width, height],
      em: height * LAMP_EM,
      page: [box.left + scrollX, box.top + scrollY],
      dpr: ratio,
    };
    sky.set({ params });
    beams.set({ params });
    glass.set({ params });
    cloudTime = glassTime = -Infinity;
    lit = { x: Infinity, y: Infinity };
  };

  // Lamp position across the button, 0..1 each way. It rests by the top right corner.
  const rest = { x: 0.86, y: 0.02 };
  const lamp = { ...rest };
  let hold = 0; // how firmly the mouse holds the lamp, 0..1
  let hover = 0;
  let mouse: { x: number; y: number } | undefined; // in the viewport

  const draw = (f: Frame, t: number) => {
    const x = left + lamp.x * width;
    const y = top + lamp.y * height;
    glassTime = t;
    // The glow behind the glass drifts so slowly that a few updates a second are enough.
    if (t - cloudTime > 0.2) {
      cloudTime = t;
      sky.set({ params: { time: t } });
      f.pass(cloudMap, sky);
    }
    // The rays are too soft to show a smaller move.
    if (Math.hypot(x - lit.x, y - lit.y) > 0.5) {
      lit = { x, y };
      beams.set({ params: { lamp: [x, y] } });
      f.pass(lightMap, beams);
    }
    glass.set({ params: { lamp: [x, y], hover } });
    f.pass(target, glass);
  };

  const ready = () => heroReady(canvas, () => pill.classList.add('is-glass'));
  void gpu.lost.then(() => pill.classList.remove('is-glass'));

  // Reduced motion: one still frame with the lamp at rest, redrawn on resize.
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) {
    new ResizeObserver(() => frame(gpu, (f) => {
      stale = true;
      fit();
      cloudTime = -Infinity;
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

  // The mouse across the button, while it is near, and whether it is on it.
  const pointer = () => {
    if (!mouse) return undefined;
    const box = pill.getBoundingClientRect();
    const x = mouse.x - box.left;
    const y = mouse.y - box.top;
    const away = Math.hypot(Math.max(-x, 0, x - box.width), Math.max(-y, 0, y - box.height));
    return away < (hold ? LEAVE : TAKE) * LAMP_EM * height ? { x: x / box.width, y: y / box.height, on: away === 0 } : undefined;
  };

  const lowerDpr = () => { maxDpr = 1; };
  const time = clock(gpu);
  let last = 0;
  visibleLoop(gpu, canvas, (f: Frame) => {
    fit();
    const t = time.time;
    const near = pointer();
    // Every tick while the lamp follows the mouse. Left alone it drifts slowly, so 30 fps do.
    if (!near && t - glassTime < 0.03) {
      f.cancel(); // an empty frame would still be submitted
      return;
    }
    const dt = Math.min(t - last, 0.1);
    last = t;
    const goal = near ?? { x: rest.x + Math.sin(t * 0.31) * 0.1, y: rest.y + Math.sin(t * 0.43) * 0.1 };
    // It glides home, and picks up speed as it comes back to the mouse.
    hold = near ? 1 + (hold - 1) * Math.exp(-dt * 4) : 0;
    const ease = 1 - Math.exp(-dt * (1.6 + 7.4 * hold));
    lamp.x += (goal.x - lamp.x) * ease;
    lamp.y += (goal.y - lamp.y) * ease;
    hover += ((near?.on ? 1 : 0) - hover) * (1 - Math.exp(-dt * 16));
    draw(f, t);
  }, [{ fps: 100, floor: 55 }, { fps: 38, enter: lowerDpr }]);
  ready();
}
