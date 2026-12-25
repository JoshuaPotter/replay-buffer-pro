import { clock, draw, effect, frame, init, sampler, surface, target as offscreen } from 'vgpu';
import type { Draw, Frame, FramePass } from 'vgpu';
import dotsShader from './hero-dots.wgsl';
import heroFieldShader from './hero-field.wgsl';
import dockShader from './hero-dock.wgsl';
import frostShader from './hero-frost.wgsl';
import lightShader from './hero-light.wgsl';
import { CLIPS, followDock } from './hero-dock';
import { showDemo } from './show-demo';
import { visibleLoop } from './visible-loop';
import type { Step } from './visible-loop';

// The dot grid's cell size and rotation. Must match CELL and ANGLE in halftone.wgsl.
const CELL = 3.5;
const ANGLE = 0.349;

// The cells of the rotated grid that cover a canvas of `size` physical pixels, with one to spare on
// each side: the first cell, and how many each way. The dots pass draws one texel for each.
function dotGrid(size: readonly [number, number], dpr: number) {
  const w = size[0] / dpr;
  const h = size[1] / dpr;
  const cos = Math.cos(ANGLE);
  const sin = Math.sin(ANGLE);
  const origin: [number, number] = [Math.floor((-sin * h) / CELL) - 1, -1];
  const cells: [number, number] = [
    Math.floor((cos * w) / CELL) + 2 - origin[0],
    Math.floor((sin * w + cos * h) / CELL) + 2 - origin[1],
  ];
  return { origin, cells };
}

// The box the copy's text lines and controls actually cover. Block elements span the whole
// column, so their own boxes would leave the space beside short lines dark.
function contentBox(copy: HTMLElement): DOMRect {
  const rects: DOMRect[] = [];
  const walker = document.createTreeWalker(copy, NodeFilter.SHOW_TEXT);
  const range = document.createRange();
  for (let node = walker.nextNode(); node; node = walker.nextNode()) {
    if (!node.textContent?.trim()) continue;
    range.selectNodeContents(node);
    rects.push(...range.getClientRects());
  }
  copy.querySelectorAll('a, button').forEach((el) => rects.push(el.getBoundingClientRect()));
  const visible = rects.filter((r) => r.width && r.height);
  if (!visible.length) return copy.getBoundingClientRect();
  const left = Math.min(...visible.map((r) => r.left));
  const top = Math.min(...visible.map((r) => r.top));
  const right = Math.max(...visible.map((r) => r.right));
  const bottom = Math.max(...visible.map((r) => r.bottom));
  return new DOMRect(left, top, right - left, bottom - top);
}

const DOTS_EVERY = 0.025; // seconds between updates of the drifting dots, about 30 a second
const LAMP_EM = 240; // as in hero-dock.wgsl
const RAYS = 260; // CSS px the rays off the panels' outlines can reach
const ROOM = 48; // CSS px a panel's own canvas reaches past it, as in hero-dock.wgsl
const FROST = 4; // cells per texel of the blurred clouds behind the glass
const LIGHT_TEXEL = 6; // CSS px per texel of the pass that draws them
const REVEAL = 0.6; // seconds the hero takes to fade in

// Draws the hero into `canvas`: the halftone field, lit from behind `anchor` and kept quiet behind
// `copy` (the headline, lead and buttons), and the glass and light of the simulated dock, `demo`.
// Without WebGPU, init() throws and the canvas stays hidden, leaving the flat black hero and a dock
// that paints itself.
export async function initHeroField(
  canvas: HTMLCanvasElement,
  anchor: HTMLElement,
  copy: HTMLElement,
  demo: HTMLElement,
): Promise<void> {
  let gpu;
  try {
    gpu = await init({ powerPreference: 'low-power' });
  } catch {
    showDemo(demo);
    return;
  }

  let maxDpr = 2;
  const pixelRatio = () => Math.min(Math.max(devicePixelRatio, 1), maxDpr);
  const target = surface(gpu, canvas, { autoResize: false });
  // Half floats: colours and radii differ from full floats by under 1/255 on screen, at half the memory.
  const dotMap = offscreen(gpu, { size: [1, 1], format: 'rgba16float', label: 'hero-dots' });
  const params = {
    size: [1, 1], flare: [0, 0], calm: [0, 0, 0, 0], time: 0, dpr: 1, calmLevel: 1, origin: [0, 0], cells: [1, 1],
    reveal: 0, stacked: 0, covered: [0, 0, 0, 0],
  };
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  let changed = true;
  let started = false; // whether everything the still frames need is set up
  const dock = followDock(demo, canvas, still, () => {
    changed = true;
    if (still && started) redraw();
  });
  const dots = effect(gpu, dotsShader, { label: 'hero-dots', set: { params, rings: dock.ripples, spans: dock.spans } });
  const lightMap = offscreen(gpu, { size: [1, 1], format: 'r16float', label: 'hero-light' });
  const linear = sampler(gpu, { minFilter: 'linear', magFilter: 'linear' });
  const frost = offscreen(gpu, { size: [1, 1], format: 'r16float', label: 'hero-frost' });
  const blur = effect(gpu, frostShader, { label: 'hero-frost', set: { dotMap, linear } });
  const field = effect(gpu, heroFieldShader, { label: 'hero-field', set: { params, dotMap, rayArea: [0, 0, 1, 1], lightMap, linear } });
  const beams = effect(gpu, lightShader, {
    label: 'hero-light',
    set: { light: { area: [0, 0, 1, 1], ...dock.rays, em: LAMP_EM } },
  });
  // A panel's sheet of glass, its buttons, then the light around a new clip. The dock, the buffer's strip
  // and the saved clips draw on the hero; a panel that can lie over the page's text, on a canvas inside itself.
  const glass = (label: string) => draw(gpu, {
    label,
    shader: dockShader,
    geometry: { topology: 'triangle-strip', vertexCount: 4 },
    blend: 'premultiplied',
    set: { params, panel: dock.panels[0].uniforms, rayArea: [0, 0, 1, 1], lightMap, linear, origin: [0, 0], frost },
  });
  const onHero = Array.from({ length: 2 + CLIPS }, () => glass('hero-dock'));
  const apart = new Map(dock.canvases.map((canvas) => [
    canvas,
    { target: surface(gpu, canvas, { autoResize: false, alphaMode: 'premultiplied', clearColor: [0, 0, 0, 0] }), draw: glass('hero-panel') },
  ]));
  await Promise.all([dots.compile(dotMap), blur.compile(frost), beams.compile(lightMap), field.compile(target), ...onHero.map((d) => d.compile(target)), ...[...apart.values()].map((a) => a.draw.compile(a.target))]);

  // The flare sits behind the dock, a little above its middle; when the hero stacks (below
  // 48rem) it moves up to the dock's top edge, lighting the clouds between text and dock. The
  // copy stays calm: faint clouds behind it side by side, none at all when stacked, where the
  // field would otherwise sit right behind the buttons.
  const wide = matchMedia('(min-width: 48rem)');
  let size: [number, number] = [1, 1]; // the canvas in CSS px
  let stale = true;
  const place = () => {
    stale = false;
    const box = canvas.getBoundingClientRect();
    size = [Math.max(box.width, 1), Math.max(box.height, 1)];
    const dpr = pixelRatio();
    const pixels: [number, number] = [Math.round(size[0] * dpr), Math.round(size[1] * dpr)];
    target.resize(pixels);
    const flare = anchor.getBoundingClientRect();
    const x = flare.left + flare.width / 2 - box.left;
    const y = flare.top + flare.height * (wide.matches ? 0.3 : 0.05) - box.top;
    const text = contentBox(copy);
    const calm = [text.left - box.left, text.top - box.top, text.right - box.left, text.bottom - box.top].map((v) => v * dpr);
    const { origin, cells } = dotGrid(pixels, dpr);
    dotMap.resize(cells); // reallocates only when the number of cells changes
    frost.resize([Math.ceil(cells[0] / FROST), Math.ceil(cells[1] / FROST)]);
    const params = {
      size: pixels, flare: [x * dpr, y * dpr], calm, dpr, origin, cells,
      calmLevel: wide.matches ? 0.5 : 0,
      stacked: wide.matches ? 0 : 1,
    };
    dots.set({ params });
    field.set({ params });
    for (const d of onHero) d.set({ params });
    for (const a of apart.values()) a.draw.set({ params: { origin, cells } });
  };

  let lit: number[] = []; // the lamp and the panels when the rays were last drawn
  let dotTime = -Infinity; // when the dots were last drawn
  let shownAt: number | undefined;
  // Draws one frame at time `t`, unless nothing would look different.
  const render = (f: Frame, t: number) => {
    if (stale) {
      place();
      dotTime = -Infinity;
    }
    const busy = dock.step(t) || changed;
    changed = false;
    shownAt ??= t;
    const reveal = still ? 1 : Math.min((t - shownAt) / REVEAL, 1);
    const ripples = dock.ripples;
    // The dots drift slowly, so they need no more than 30 updates a second unless a ring is passing.
    const dotsDue = t - dotTime > DOTS_EVERY || ripples.some((r) => r[3] > 0);
    if (!dotsDue && !busy && reveal === 1) return;
    if (dotsDue) {
      dotTime = t;
      dots.set({ params: { time: t }, rings: ripples, spans: dock.spans });
      f.pass(dotMap, dots);
      f.pass(frost, blur);
    }
    // The rays only change with the lamp and the glass, and are too soft to show a move under a pixel.
    const { rays, panels } = dock;
    const light = [...rays.lamp, ...rays.panels.flat()];
    if (light.some((v, i) => !(Math.abs(v - lit[i]) <= 0.8))) {
      lit = light;
      const boxes = rays.panels.filter((box) => box[2] > 0);
      const left = Math.min(...boxes.map((b) => b[0])) - RAYS;
      const top = Math.min(...boxes.map((b) => b[1])) - RAYS;
      const area = [
        left, top,
        Math.max(...boxes.map((b) => b[0] + b[2])) + RAYS - left,
        Math.max(...boxes.map((b) => b[1] + b[3])) + RAYS - top,
      ];
      lightMap.resize([Math.ceil(area[2] / LIGHT_TEXEL), Math.ceil(area[3] / LIGHT_TEXEL)]);
      beams.set({ light: { area, ...rays } });
      for (const d of [field, ...onHero, ...[...apart.values()].map((a) => a.draw)]) d.set({ rayArea: area });
      f.pass(lightMap, beams);
    }
    // Under the dock on the hero the field would never show. Its corners are round, so stay clear of them.
    const here = panels.filter((panel) => !panel.canvas);
    const [x, y, w, h] = panels[0].uniforms.box;
    const covered = !panels[0].canvas && reveal === 1 ? [x + 8, y + 8, x + w - 8, y + h - 8] : [0, 0, 0, 0];
    field.set({ params: { time: t, reveal, covered } });
    here.forEach(({ uniforms }, i) => onHero[i].set({ params: { time: t, reveal }, panel: uniforms }));
    const paint = (pass: FramePass, glass: Draw, { keys, glow }: { keys: number[][]; glow: number }) => {
      pass.draw(glass, { firstInstance: 0 });
      pass.draw(glass, { firstInstance: 2, instances: keys.length });
      if (glow > 0) pass.draw(glass, { firstInstance: 1 });
    };
    f.pass(target, (pass) => {
      pass.draw(field);
      here.forEach(({ uniforms }, i) => paint(pass, onHero[i], uniforms));
    });
    for (const { canvas, uniforms } of panels) {
      const own = canvas && apart.get(canvas);
      if (!own) continue;
      const dpr = pixelRatio();
      const [left, top, width, height] = uniforms.box;
      const pixels = [width, height].map((v) => Math.max(Math.round((v + ROOM * 2) * dpr), 1)) as [number, number];
      if (pixels.some((v, i) => v !== own.target.size[i])) own.target.resize(pixels);
      own.draw.set({ params: { size: pixels, dpr, time: t, reveal }, origin: [left - ROOM, top - ROOM], panel: uniforms });
      f.pass(own.target, (pass) => paint(pass, own.draw, uniforms));
    }
  };
  function redraw() {
    // Once per task, after the page has settled into its new state.
    requestAnimationFrame(() => frame(gpu!, (f) => render(f, 2.5)));
  }

  const restale = () => {
    stale = true;
    dock.wake();
  };
  for (const el of [canvas, anchor, copy]) new ResizeObserver(restale).observe(el);
  void document.fonts.ready.then(restale); // web fonts rewrap the text lines
  void gpu.lost.then(() => {
    canvas.classList.remove('is-ready');
    demo.classList.remove('is-lit', 'is-apart');
  });

  // The dock hands its painting over in the frame that first paints it, so it never blinks.
  const show = () => {
    canvas.classList.add('is-ready');
    showDemo(demo);
  };
  // Reduced motion: still frames, drawn only when the page changes.
  if (still) {
    started = true;
    redraw();
    requestAnimationFrame(show);
    return;
  }

  // As in the footer: 100 draws every tick up to 100 Hz and never under 60 above that, and 38 gives
  // about 30. It only draws that often while something moves.
  const steps: Step[] = [{ fps: 100, floor: 55 }];
  if (devicePixelRatio > 1) steps.push({ fps: 100, floor: 55, enter: () => { maxDpr = 1; restale(); } });
  steps.push({ fps: 38 });
  const time = clock(gpu);
  visibleLoop(gpu, canvas, (f: Frame) => {
    render(f, time.time);
    show();
  }, steps);
}
