// Measures the signed distance field of glyph-sdf.ts's letter bitmap, off the main thread.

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

// Blurs the coverage a little (1 4 6 4 1, along one axis). The glyph's own edge ramps are a pixel wide, too
// steep to tell where between two pixels they cross one half. Texels near the border stay as they are, 0.
function soften(cover: Float32Array, step: number): Float32Array {
  const out = new Float32Array(cover.length);
  for (let i = 2 * step; i < cover.length - 2 * step; i++) {
    out[i] = (cover[i - 2 * step] + cover[i + 2 * step] + 4 * (cover[i - step] + cover[i + step]) + 6 * cover[i]) / 16;
  }
  return out;
}

// edt works in whole pixels, which would show on curves as ridges in the bevel. So close to the letters,
// measure from the outline itself: the line where the coverage crosses one half, traced between pixel
// centres (marching squares).
function traceNear(cover: Float32Array, w: number, h: number, reach: number): Float32Array {
  const near = new Float32Array(w * h).fill(INF); // squared distance to the outline
  const cut = (a: number, b: number) => (0.5 - a) / (b - a);
  const measure = (ax: number, ay: number, bx: number, by: number) => {
    const dx = bx - ax;
    const dy = by - ay;
    const length2 = Math.max(dx * dx + dy * dy, 1e-12);
    const x1 = Math.min(w - 1, Math.floor(Math.max(ax, bx) + reach));
    const y1 = Math.min(h - 1, Math.floor(Math.max(ay, by) + reach));
    for (let y = Math.max(0, Math.ceil(Math.min(ay, by) - reach)); y <= y1; y++) {
      for (let x = Math.max(0, Math.ceil(Math.min(ax, bx) - reach)); x <= x1; x++) {
        const t = Math.max(0, Math.min(1, ((x - ax) * dx + (y - ay) * dy) / length2));
        const d = (x - ax - t * dx) ** 2 + (y - ay - t * dy) ** 2;
        if (d < near[y * w + x]) near[y * w + x] = d;
      }
    }
  };
  for (let y = 0; y < h - 1; y++) {
    for (let x = 0; x < w - 1; x++) {
      const i = y * w + x;
      const [a, b, c, d] = [cover[i], cover[i + 1], cover[i + w + 1], cover[i + w]]; // clockwise
      const cuts: number[] = [];
      if (a < 0.5 !== b < 0.5) cuts.push(x + cut(a, b), y);
      if (b < 0.5 !== c < 0.5) cuts.push(x + 1, y + cut(b, c));
      if (c < 0.5 !== d < 0.5) cuts.push(x + cut(d, c), y + 1);
      if (d < 0.5 !== a < 0.5) cuts.push(x, y + cut(a, d));
      for (let n = 0; n < cuts.length; n += 4) measure(cuts[n], cuts[n + 1], cuts[n + 2], cuts[n + 3]);
    }
  }
  return near;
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

self.onmessage = ({ data: { bitmap, emTexels, reach } }: MessageEvent<{ bitmap: ImageBitmap; emTexels: number; reach: number }>) => {
  const width = bitmap.width / 2;
  const height = bitmap.height / 2;
  const ctx = new OffscreenCanvas(width, height).getContext('2d', { willReadFrequently: true })!;
  ctx.drawImage(bitmap, 0, 0, width, height);
  bitmap.close();

  const alpha = ctx.getImageData(0, 0, width, height).data;
  const outer = new Float64Array(width * height);
  const inner = new Float64Array(width * height);
  const cover = new Float32Array(width * height);
  for (let i = 0; i < outer.length; i++) {
    const a = cover[i] = alpha[i * 4 + 3] / 255;
    // Partly covered pixels sit on the edge, so their coverage gives a subpixel distance.
    outer[i] = a === 1 ? 0 : a === 0 ? INF : Math.max(0, 0.5 - a) ** 2;
    inner[i] = a === 0 ? 0 : a === 1 ? INF : Math.max(0, a - 0.5) ** 2;
  }
  edt(outer, width, height);
  edt(inner, width, height);

  const soft = soften(soften(cover, 1), width);
  const near = traceNear(soft, width, height, reach);
  const field = new Float32Array(width * height); // texels, positive inside
  for (let i = 0; i < field.length; i++) {
    if (near[i] <= reach * reach) field[i] = Math.sqrt(near[i]) * (soft[i] < 0.5 ? -1 : 1);
    else field[i] = Math.sqrt(inner[i]) - Math.sqrt(outer[i]);
  }

  const data = new Uint16Array(field.length);
  for (let i = 0; i < data.length; i++) data[i] = toHalf(Math.max(-4, Math.min(4, field[i] / emTexels)));
  // Which way the distance grows, over a 3x3 Sobel. The field's border is never inside a letter.
  const slopes = new Uint16Array(field.length * 2);
  for (let y = 1; y < height - 1; y++) {
    for (let x = 1; x < width - 1; x++) {
      const i = y * width + x;
      if (field[i] < -2) continue;
      const [nw, n, ne] = [field[i - width - 1], field[i - width], field[i - width + 1]];
      const [sw, s, se] = [field[i + width - 1], field[i + width], field[i + width + 1]];
      slopes[i * 2] = toHalf((ne - nw + 2 * (field[i + 1] - field[i - 1]) + se - sw) / 8);
      slopes[i * 2 + 1] = toHalf((sw - nw + 2 * (s - n) + se - ne) / 8);
    }
  }
  self.postMessage({ data, slopes }, { transfer: [data.buffer, slopes.buffer] });
};
