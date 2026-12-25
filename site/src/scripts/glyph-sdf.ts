// Turns the footer wordmark's DOM text into a signed distance field the stage shader can bevel.

const INF = 1e20;

// Exact 1D squared distance transform (Felzenszwalb and Huttenlocher), over one row or column.
function edt1d(grid: Float64Array, offset: number, stride: number, n: number, f: Float64Array, v: Uint16Array, z: Float64Array): void {
  v[0] = 0;
  z[0] = -INF;
  z[1] = INF;
  f[0] = grid[offset];
  for (let q = 1, k = 0, s = 0; q < n; q++) {
    f[q] = grid[offset + q * stride];
    do {
      const r = v[k];
      s = (f[q] - f[r] + q * q - r * r) / (q - r) / 2;
    } while (s <= z[k] && --k > -1);
    k++;
    v[k] = q;
    z[k] = s;
    z[k + 1] = INF;
  }
  for (let q = 0, k = 0; q < n; q++) {
    while (z[k + 1] < q) k++;
    const r = v[k];
    grid[offset + q * stride] = f[r] + (q - r) * (q - r);
  }
}

function edt(grid: Float64Array, w: number, h: number): void {
  const n = Math.max(w, h);
  const f = new Float64Array(n);
  const v = new Uint16Array(n);
  const z = new Float64Array(n + 1);
  for (let x = 0; x < w; x++) edt1d(grid, x, w, h, f, v, z);
  for (let y = 0; y < h; y++) edt1d(grid, y * w, 1, w, f, v, z);
}

// Float32 bits to float16 bits, for values well inside the half range (tiny ones become 0).
const f32 = new Float32Array(1);
const u32 = new Uint32Array(f32.buffer);
function toHalf(value: number): number {
  f32[0] = value;
  const bits = u32[0];
  const exponent = ((bits >> 23) & 0xff) - 112;
  return ((bits >> 16) & 0x8000) | (exponent <= 0 ? 0 : (exponent << 10) | ((bits >> 13) & 0x3ff));
}

export interface GlyphField {
  width: number;
  height: number;
  /** Half floats: distance to the nearest letter edge in CSS px, positive inside the letters. */
  data: Uint16Array<ArrayBuffer>;
}

// Draws each letter of `lines` where the browser laid it out inside `box`, then measures distances.
export function glyphField(lines: HTMLElement[], box: DOMRect, maxWidth: number): GlyphField | null {
  const scale = Math.min(1, maxWidth / box.width);
  const width = Math.round(box.width * scale);
  const height = Math.round(box.height * scale);
  const ctx = new OffscreenCanvas(width, height).getContext('2d', { willReadFrequently: true });
  if (!ctx) return null;

  ctx.scale(width / box.width, height / box.height);
  const range = document.createRange();
  for (const line of lines) {
    const text = line.firstChild;
    if (!(text instanceof Text)) continue;
    const style = getComputedStyle(line);
    ctx.font = `${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
    // An inline box's top is one font ascent above the baseline, whatever the line height.
    const ascent = ctx.measureText('R').fontBoundingBoxAscent;
    for (let i = 0; i < text.length; i++) {
      range.setStart(text, i);
      range.setEnd(text, i + 1);
      const rect = range.getBoundingClientRect();
      ctx.fillText(text.data[i], rect.left - box.left, rect.top - box.top + ascent);
    }
  }

  const alpha = ctx.getImageData(0, 0, width, height).data;
  const outer = new Float64Array(width * height);
  const inner = new Float64Array(width * height);
  for (let i = 0; i < outer.length; i++) {
    const a = alpha[i * 4 + 3] / 255;
    // Partly covered pixels sit on the edge, so their coverage gives a subpixel distance.
    outer[i] = a === 1 ? 0 : a === 0 ? INF : Math.max(0, 0.5 - a) ** 2;
    inner[i] = a === 0 ? 0 : a === 1 ? INF : Math.max(0, a - 0.5) ** 2;
  }
  edt(outer, width, height);
  edt(inner, width, height);

  const data = new Uint16Array(width * height);
  for (let i = 0; i < data.length; i++) {
    const d = (Math.sqrt(inner[i]) - Math.sqrt(outer[i])) / scale;
    data[i] = toHalf(Math.max(-500, Math.min(500, d)));
  }
  return { width, height, data };
}
