import { clock, effect, frame, init, sampler, surface, target as offscreen, texture } from 'vgpu';
import type { Frame, Gpu } from 'vgpu';
import { glyphField } from './glyph-sdf';
import type { GlyphField } from './glyph-sdf';
import cloudShader from './stage-clouds.wgsl';
import lightShader from './stage-light.wgsl';
import stageShader from './stage-wordmark.wgsl';
import { visibleLoop } from './visible-loop';
import type { Step } from './visible-loop';

const CLOUD_TEXEL = 4; // CSS px per texel of the clouds pass
const LIGHT_TEXEL = 5; // and of the light pass, which costs more and is softer

// How many times in a row to start again after a failure, and how long a run must last to reset the count.
const RETRIES = 4;
const STABLE = 60_000;

// Draws the footer's wordmark as bevelled glass over the hero's particle clouds. An unseen lamp
// follows the mouse, lights the glass and throws rays off the letters' outlines. The DOM text gives
// the letters' size and position, and stays visible if WebGPU isn't available. The browser can take
// the GPU away at any time (sleep, a driver reset, a crash of its GPU process), so this starts again
// when it does.
export async function initStageWordmark(stage: HTMLElement, canvas: HTMLCanvasElement): Promise<void> {
  const lines = [...stage.querySelectorAll<HTMLElement>('[data-stage-line]')];
  if (!lines.length) return;

  let baking: Promise<GlyphField> | undefined; // kept, so starting again only has to upload the field
  for (let failures = 0; failures <= RETRIES; failures++) {
    if (failures) await new Promise((resolve) => setTimeout(resolve, 250 * 2 ** failures));
    await tabVisible();
    const started = performance.now();
    const ended = new AbortController();
    let gpu: Gpu | undefined;
    try {
      // Baking takes longer than starting the GPU, so it runs alongside.
      baking ??= bake(lines);
      baking.catch(() => { baking = undefined; }); // measure again next time
      gpu = await init({ powerPreference: 'low-power' });
      // Compiling can fail or never finish on a lost device, so the loss ends the run either way.
      const { lost } = gpu;
      await Promise.race([lost, run(gpu, stage, canvas, lines, baking, ended.signal).then(() => lost)]);
    } catch (error) {
      console.warn('Footer wordmark failed to draw', error);
    }
    stage.classList.remove('is-ready');
    ended.abort();
    gpu?.dispose();
    if (performance.now() - started > STABLE) failures = 0; // the next wait is the shortest one
  }
}

function tabVisible(): Promise<void> {
  return new Promise((resolve) => {
    const check = () => {
      if (document.visibilityState !== 'visible') return;
      document.removeEventListener('visibilitychange', check);
      resolve();
    };
    document.addEventListener('visibilitychange', check);
    check();
  });
}

// The letters' distance field, in em, so a resize only has to place it again.
async function bake(lines: HTMLElement[]): Promise<GlyphField> {
  const { fontWeight, fontFamily } = getComputedStyle(lines[0]);
  // If the font can't be downloaded, the text shows in its fallback and the glass takes that shape.
  await document.fonts.load(`${fontWeight} 100px ${fontFamily}`, lines[0].textContent ?? '').catch(() => {});
  const field = await glyphField(lines);
  if (!field) throw new Error('The letters could not be measured');
  return field;
}

// Sets the scene up on `gpu` and draws it until the GPU is lost. `signal` removes its listeners.
async function run(
  gpu: Gpu,
  stage: HTMLElement,
  canvas: HTMLCanvasElement,
  lines: HTMLElement[],
  baking: Promise<GlyphField>,
  signal: AbortSignal,
): Promise<void> {
  const target = surface(gpu, canvas, { autoResize: false });
  const cloudMap = offscreen(gpu, { size: [1, 1], format: 'r8unorm', label: 'stage-clouds' });
  const linear = sampler(gpu, { minFilter: 'linear', magFilter: 'linear' });
  const lightMap = offscreen(gpu, { size: [1, 1], format: 'r16float', label: 'stage-light' });
  const sky = effect(gpu, cloudShader, { label: 'stage-clouds', set: { params: { size: [1, 1], time: 0 } } });
  const letters = { field: [0, 0, 1, 1], shift: [0, 0], split: 0, em: 1 };
  const beams = effect(gpu, lightShader, {
    label: 'stage-light',
    set: { params: { size: [1, 1], lamp: [0, 0] }, letters, linear },
  });
  const scene = effect(gpu, stageShader, {
    label: 'stage',
    set: { params: { size: [1, 1], lamp: [0, 0], time: 0, dpr: 1 }, letters, linear, cloudMap, lightMap },
  });

  const [field] = await Promise.all([baking, sky.compile(cloudMap), beams.compile(lightMap), scene.compile(target)]);
  if (signal.aborted) return;
  const upload = (label: string, format: GPUTextureFormat, data: Uint16Array<ArrayBuffer>) => {
    const map = texture(gpu, { kind: '2d', size: [field.width, field.height], format, usage: ['texture_binding', 'copy_dst'], label });
    gpu.gpu.queue.writeTexture({ texture: map.gpu }, data, { bytesPerRow: data.byteLength / field.height }, [field.width, field.height]);
    return map;
  };
  const glyphs = upload('wordmark', 'r16float', field.data);
  beams.set({ glyphs });
  scene.set({ glyphs, slopes: upload('wordmark-slopes', 'rg16float', field.slopes) });

  // The field follows the first line, and `shift` is how far the last one is from where it was baked.
  const place = () => {
    const box = canvas.getBoundingClientRect();
    const line = lines[0].getBoundingClientRect();
    const last = lines[lines.length - 1].getBoundingClientRect();
    const em = parseFloat(getComputedStyle(lines[0]).fontSize);
    const { origin, size } = field;
    const letters = {
      field: [line.left - box.left + origin[0] * em, line.top - box.top + origin[1] * em, size[0] * em, size[1] * em],
      shift: [(last.left - line.left) / em - field.last[0], (last.top - line.top) / em - field.last[1]],
      split: field.split,
      em,
    };
    beams.set({ letters });
    scene.set({ letters });
  };

  // The canvas's size in CSS px and its device pixels per CSS px, as last fitted.
  let width = 0;
  let height = 0;
  let dpr = 0;
  let maxDpr = 1.5;
  let cloudTime = -Infinity; // when the clouds were last drawn
  let lightTime = -Infinity; // and the rays
  let lit = [0, 0]; // where the lamp was then
  // Called before every frame. Reading the size forces layout, so the canvas keeps up with the page
  // within the same frame.
  const fit = () => {
    const w = Math.max(canvas.clientWidth, 1);
    const h = Math.max(canvas.clientHeight, 1);
    const ratio = Math.min(Math.max(devicePixelRatio, 1), maxDpr);
    if (w === width && h === height && ratio === dpr) return;
    [width, height, dpr] = [w, h, ratio];
    target.resize([Math.round(w * ratio), Math.round(h * ratio)]);
    cloudMap.resize([Math.ceil(w / CLOUD_TEXEL), Math.ceil(h / CLOUD_TEXEL)]);
    lightMap.resize([Math.ceil(w / LIGHT_TEXEL), Math.ceil(h / LIGHT_TEXEL)]);
    sky.set({ params: { size: [w, h] } });
    cloudTime = lightTime = -Infinity;
    beams.set({ params: { size: [w, h] } });
    scene.set({ params: { size: [w, h], dpr: ratio } });
    place();
  };

  // Lamp position across the canvas, 0..1 each way.
  const rest = { x: 0.78, y: 0.68 };
  const lamp = { ...rest };
  let pointer: { x: number; y: number } | undefined;

  const draw = (f: Frame, t: number) => {
    // The clouds drift slowly, so about 30 updates a second are enough at any frame rate.
    const cloudsDue = t - cloudTime > 0.025;
    if (cloudsDue) {
      cloudTime = t;
      sky.set({ params: { time: t } });
      f.pass(cloudMap, sky);
    }
    const at = [lamp.x * width, lamp.y * height];
    // The rays take the frames between, so at 60 fps no frame draws both. They only change with the lamp.
    const moved = lightTime < 0 || Math.hypot(at[0] - lit[0], at[1] - lit[1]) > 0.05;
    if (moved && (!cloudsDue || t - lightTime > 0.025)) {
      lightTime = t;
      lit = at;
      beams.set({ params: { lamp: at } });
      f.pass(lightMap, beams);
    }
    scene.set({ params: { lamp: at, time: t } });
    f.pass(target, scene);
  };

  const ready = () => requestAnimationFrame(() => { if (!signal.aborted) stage.classList.add('is-ready'); });

  // Reduced motion: one still frame with the lamp at rest, redrawn on resize.
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) {
    const drawStill = () => frame(gpu, (f) => {
      fit();
      draw(f, 4);
    });
    drawStill();
    const resized = new ResizeObserver(drawStill);
    resized.observe(canvas);
    signal.addEventListener('abort', () => resized.disconnect());
    ready();
    return;
  }

  stage.addEventListener('pointermove', (e) => {
    if (e.pointerType !== 'mouse') return;
    const box = canvas.getBoundingClientRect();
    pointer = { x: (e.clientX - box.left) / box.width, y: (e.clientY - box.top) / box.height };
  }, { signal });
  stage.addEventListener('pointerleave', () => { pointer = undefined; }, { signal });

  // vgpu skips a tick that comes sooner than 1000/fps after the last, so 100 draws every tick up to
  // 100 Hz and every 2nd or 3rd above that, never under 60 (a cap of 60 would give 45 on 90 Hz and
  // 37 on 75 Hz). 38 gives 30 fps or a little over at any refresh rate.
  const lowerDpr = () => { maxDpr = 1; };
  const steps: Step[] = [{ fps: 100, floor: 55 }];
  if (devicePixelRatio > 1) steps.push({ fps: 100, floor: 55, enter: lowerDpr });
  steps.push({ fps: 38, enter: lowerDpr });

  const time = clock(gpu);
  let last = 0;
  visibleLoop(gpu, canvas, (f: Frame) => {
    fit();
    const t = time.time;
    const dt = Math.min(t - last, 0.1);
    last = t;
    // Left alone, the lamp drifts slowly around its resting place.
    const goal = pointer ?? { x: rest.x + Math.sin(t * 0.31) * 0.12, y: rest.y + Math.sin(t * 0.43) * 0.08 };
    const ease = 1 - Math.exp(-dt * (pointer ? 3.5 : 1.2));
    lamp.x += (goal.x - lamp.x) * ease;
    lamp.y += (goal.y - lamp.y) * ease;
    draw(f, t);
  }, steps);
  ready();
}
