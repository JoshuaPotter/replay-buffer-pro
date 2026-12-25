// Turns the footer wordmark's DOM text into a signed distance field the stage shader can bevel.

// Texels per em, whatever the page width, so a resize doesn't need a new field.
const EM_TEXELS = 240;
// Space around the lines, in em. The field is sampled clamp-to-edge, so its border must miss the letters.
const PAD = 0.1;
// How far from the outline distances are exact, in em: past the shader's bevel (0.05).
const REACH = 0.06;

type Maps = Pick<GlyphField, 'data' | 'slopes'>;

export interface GlyphField {
  width: number;   // texels
  height: number;
  /** Half floats: distance to the nearest letter edge in em, positive inside the letters. */
  data: Uint16Array<ArrayBuffer>;
  /** Half float pairs: the distance's gradient, for the bevel's normals. Zero outside the letters. */
  slopes: Uint16Array<ArrayBuffer>;
  /** Top-left corner of the field from the top-left of the first line's box, in em. */
  origin: [number, number];
  /** Size of the field in em. */
  size: [number, number];
  /** Where to cut the last line from the one above it, in em from the field's top. */
  split: number;
  /** Where the last line's box was baked, from the first line's, in em. */
  last: [number, number];
}

// Draws each letter of `lines` as the browser set it, then has a worker measure distances. The lines
// are always stacked, however the page arranges them: the shader moves the last one into place.
export async function glyphField(lines: HTMLElement[]): Promise<GlyphField | null> {
  if (lines.length < 2 || !lines.some((line) => line.textContent)) return null;
  const em = parseFloat(getComputedStyle(lines[0]).fontSize);
  const boxes = lines.map((line) => line.getBoundingClientRect());
  const pitch = boxes[1].top - boxes[0].top; // the second line is always under the first
  const below = (lines.length - 1) * pitch; // the last line's top
  const pad = PAD * em;
  const width = Math.ceil((Math.max(...boxes.map((b) => b.width)) / em + 2 * PAD) * EM_TEXELS);
  const height = Math.ceil(((below + boxes[lines.length - 1].height) / em + 2 * PAD) * EM_TEXELS);

  // Drawn at twice the size, which the worker halves: browsers draw smaller text as font-smoothed
  // bitmaps, whose edges are off by a fraction of a pixel and leave ridges in the bevel's curves.
  const canvas = new OffscreenCanvas(width * 2, height * 2);
  const ctx = canvas.getContext('2d', { willReadFrequently: true });
  if (!ctx) return null;

  ctx.scale(2 * EM_TEXELS / em, 2 * EM_TEXELS / em);
  const range = document.createRange();
  let split = 0;
  for (const [n, line] of lines.entries()) {
    const text = line.firstChild;
    if (!(text instanceof Text)) continue;
    const style = getComputedStyle(line);
    ctx.font = `${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
    // An inline box's top is one font ascent above the baseline, whatever the line height.
    const ascent = ctx.measureText('R').fontBoundingBoxAscent;
    const baseline = pad + n * pitch + ascent;
    // Halfway from the baseline above to this line's cap tops. The last line's is the one kept.
    split = (baseline - (pitch + ctx.measureText('O').actualBoundingBoxAscent) / 2) / em;
    for (let i = 0; i < text.length; i++) {
      range.setStart(text, i);
      range.setEnd(text, i + 1);
      ctx.fillText(text.data[i], pad + range.getBoundingClientRect().left - boxes[n].left, baseline);
    }
  }

  const bitmap = canvas.transferToImageBitmap();
  const worker = new Worker(new URL('./glyph-sdf.worker.ts', import.meta.url), { type: 'module' });
  const maps = await new Promise<Maps | null>((resolve) => {
    worker.onmessage = (e: MessageEvent<Maps>) => resolve(e.data);
    worker.onerror = () => resolve(null);
    worker.postMessage({ bitmap, emTexels: EM_TEXELS, reach: REACH * EM_TEXELS }, [bitmap]);
  });
  worker.terminate();
  return maps && {
    width,
    height,
    ...maps,
    origin: [-PAD, -PAD],
    size: [width / EM_TEXELS, height / EM_TEXELS],
    split,
    last: [0, below / em],
  };
}
