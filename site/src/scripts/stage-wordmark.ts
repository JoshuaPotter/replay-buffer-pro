import { clock, effect, frame, init, sampler, surface, texture } from 'vgpu';
import type { Frame, Texture } from 'vgpu';
import { glyphField } from './glyph-sdf';
import stageShader from './stage-wordmark.wgsl';
import { visibleLoop } from './visible-loop';

// Draws the footer's wordmark as bevelled glass over the hero's particle clouds. An unseen lamp
// lights the glass and follows the mouse. The DOM text gives the letters' size and position, and
// stays visible if WebGPU isn't available.
export async function initStageWordmark(stage: HTMLElement, canvas: HTMLCanvasElement): Promise<void> {
  const lines = [...stage.querySelectorAll<HTMLElement>('[data-stage-line]')];
  if (!lines.length) return;

  let gpu;
  try {
    gpu = await init({ powerPreference: 'low-power' });
  } catch {
    return;
  }
  const { fontWeight, fontFamily } = getComputedStyle(lines[0]);
  await document.fonts.load(`${fontWeight} 100px ${fontFamily}`, lines[0].textContent ?? '');

  // The letters' distance field, replaced whenever the text is laid out again.
  let glyphs: Texture | undefined;
  const bake = () => {
    const field = glyphField(lines, canvas.getBoundingClientRect(), 1400);
    if (!field) return;
    const { width, height, data } = field;
    const next = texture(gpu, { kind: '2d', size: [width, height], format: 'r16float', usage: ['texture_binding', 'copy_dst'], label: 'wordmark' });
    gpu.gpu.queue.writeTexture({ texture: next.gpu }, data, { bytesPerRow: width * 2 }, [width, height]);
    scene.set({ glyphs: next });
    glyphs?.destroy();
    glyphs = next;
  };

  const target = surface(gpu, canvas, { dpr: [1, 1.5] });
  const scene = effect(gpu, stageShader, {
    label: 'stage',
    set: {
      params: { size: [1, 1], lamp: [0, 0], em: 1, time: 0, dpr: 1 },
      linear: sampler(gpu, { minFilter: 'linear', magFilter: 'linear' }),
    },
  });
  bake();
  if (!glyphs) return;
  await scene.compile(target);

  // Read inside a frame, once vgpu has fitted the surface to the canvas.
  const dpr = () => target.size[0] / Math.max(canvas.clientWidth, 1);

  // Lamp position across the canvas, 0..1 each way.
  const rest = { x: 0.78, y: 0.5 };
  const lamp = { ...rest };
  let pointer: { x: number; y: number } | undefined;
  const at = () => [lamp.x * canvas.clientWidth, lamp.y * canvas.clientHeight];
  const place = () => {
    scene.set({ params: { size: [canvas.clientWidth, canvas.clientHeight], em: parseFloat(getComputedStyle(lines[0]).fontSize) } });
  };
  place();

  const ready = () => requestAnimationFrame(() => stage.classList.add('is-ready'));
  void gpu.lost.then(() => stage.classList.remove('is-ready'));

  // Reduced motion: one still frame with the lamp at rest, redrawn only on resize.
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const drawStill = () => frame(gpu, (f) => {
    scene.set({ params: { lamp: at(), time: 4, dpr: dpr() } });
    f.pass(target, scene);
  });

  // The old letters stretch with the canvas while it resizes, then are measured again.
  let settle = 0;
  new ResizeObserver(() => {
    place();
    if (still) drawStill();
    clearTimeout(settle);
    settle = window.setTimeout(() => {
      bake();
      if (still) drawStill();
    }, 150);
  }).observe(canvas);

  if (still) {
    ready();
    return;
  }

  stage.addEventListener('pointermove', (e) => {
    if (e.pointerType !== 'mouse') return;
    const box = canvas.getBoundingClientRect();
    pointer = { x: (e.clientX - box.left) / box.width, y: (e.clientY - box.top) / box.height };
  });
  stage.addEventListener('pointerleave', () => { pointer = undefined; });

  const time = clock(gpu);
  let last = 0;
  visibleLoop(gpu, canvas, (f: Frame) => {
    const t = time.time;
    const dt = Math.min(t - last, 0.1);
    last = t;
    // Left alone, the lamp drifts slowly around its resting place.
    const goal = pointer ?? { x: rest.x + Math.sin(t * 0.31) * 0.12, y: rest.y + Math.sin(t * 0.43) * 0.08 };
    const ease = 1 - Math.exp(-dt * (pointer ? 3.5 : 1.2));
    lamp.x += (goal.x - lamp.x) * ease;
    lamp.y += (goal.y - lamp.y) * ease;
    scene.set({ params: { lamp: at(), time: t, dpr: dpr() } });
    f.pass(target, scene);
  });
  ready();
}
