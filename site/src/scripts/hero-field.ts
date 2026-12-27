import { clock, effect, frame, surface, target as offscreen } from 'vgpu';
import type { Frame } from 'vgpu';
import dotsShader from './hero-dots.wgsl';
import heroFieldShader from './hero-field.wgsl';
import { heroGpu } from './hero-gpu';
import { heroReady } from './hero-reveal';
import { visibleLoop } from './visible-loop';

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

// Draws the hero's halftone field into `canvas`, lit from behind `anchor` (the dock) and kept
// quiet behind `copy` (the headline, lead and buttons). Without WebGPU, init() throws and the
// canvas stays hidden, leaving the flat black hero.
export async function initHeroField(
  canvas: HTMLCanvasElement,
  anchor: HTMLElement | null,
  copy: HTMLElement | null,
): Promise<void> {
  let gpu;
  try {
    gpu = await heroGpu();
  } catch {
    heroReady(canvas);
    return;
  }

  const target = surface(gpu, canvas, { dpr: [1, 2] });
  const grid = dotGrid(target.size, target.dpr);
  // Half floats: colours and radii differ from full floats by under 1/255 on screen, at half the memory.
  const dotMap = offscreen(gpu, { size: grid.cells, format: 'rgba16float', label: 'hero-dots' });
  const params = { size: target.size, flare: [0, 0], calm: [0, 0, 0, 0], time: 0, dpr: target.dpr, calmLevel: 1, origin: grid.origin };
  const dots = effect(gpu, dotsShader, { label: 'hero-dots', set: { params } });
  const field = effect(gpu, heroFieldShader, { set: { params, dotMap } });
  await Promise.all([dots.compile(dotMap), field.compile(target)]);

  // The flare sits behind the dock, a little above its middle; when the hero stacks (below
  // 48rem) it moves up to the dock's top edge, lighting the clouds between text and dock. The
  // clouds are fainter behind the copy (calmLevel), but less so when stacked, where the copy
  // spans the screen and leaves no open field beside it.
  const wide = matchMedia('(min-width: 48rem)');
  const place = () => {
    const box = canvas.getBoundingClientRect();
    const dpr = target.size[0] / Math.max(box.width, 1);
    const dock = (anchor ?? canvas).getBoundingClientRect();
    const x = dock.left + dock.width / 2 - box.left;
    const y = dock.top + dock.height * (wide.matches ? 0.4 : 0.05) - box.top;
    const text = copy ? contentBox(copy) : undefined;
    const calm = text
      ? [(text.left - box.left) * dpr, (text.top - box.top) * dpr, (text.right - box.left) * dpr, (text.bottom - box.top) * dpr]
      : [0, 0, 0, 0];
    const { origin, cells } = dotGrid(target.size, dpr);
    dotMap.resize(cells); // reallocates only when the number of cells changes
    const params = { size: target.size, flare: [x * dpr, y * dpr], calm, dpr, calmLevel: wide.matches ? 0.5 : 0.75, origin };
    dots.set({ params });
    field.set({ params });
  };
  target.onResize(place);
  for (const el of [anchor, copy]) if (el) new ResizeObserver(place).observe(el);
  void document.fonts.ready.then(place); // web fonts rewrap the text lines

  const time = clock(gpu);
  const draw = (f: Frame, t: number) => {
    dots.set({ params: { time: t } });
    field.set({ params: { time: t } });
    f.pass(dotMap, dots);
    f.pass(target, field);
  };
  const render = (f: Frame) => draw(f, time.time);

  const reveal = () => heroReady(canvas, () => canvas.classList.add('is-ready'));

  // Reduced motion: one still frame, redrawn only when the hero resizes.
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) {
    const still = () => frame(gpu, (f) => draw(f, 2.5));
    still();
    reveal();
    new ResizeObserver(() => still()).observe(canvas);
    return;
  }

  visibleLoop(gpu, canvas, render);
  reveal();

  void gpu.lost.then(() => canvas.classList.remove('is-ready'));
}
