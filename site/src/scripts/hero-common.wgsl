// What the hero's shaders share: the dots (hero-dots.wgsl), the field (hero-field.wgsl) and the dock
// on it (hero-dock.wgsl).
import { saturate } from "@vgpu/wgsl-std/math";
import { gridOf, dotCover, SILVER_DARK, SILVER_LIGHT } from "./halftone.wgsl";

export struct Params {
  size: vec2f,     // canvas size in physical pixels
  flare: vec2f,    // flare centre in physical pixels
  calm: vec4f,     // box kept quiet behind the hero copy (x0, y0, x1, y1), physical pixels
  time: f32,       // seconds
  dpr: f32,
  calmLevel: f32,  // how much of the field shows inside the calm box, 0..1
  origin: vec2i,   // the grid cell in the first texel of the dots pass
  reveal: f32,     // 0..1 as the hero fades in
  covered: vec4f,  // the box the dock's glass paints over (x0, y0, x1, y1), CSS px
  stacked: f32,    // 1 where the copy sits above the dock instead of beside it
}

export const STRENGTH = 0.6; // of the whole field, under the copy
const TAU = 6.2831853;
const BREATH = 7.0;   // seconds per pulse

// 0 at rest, 1 at the top of each breath, eased by the cosine.
export fn breath(t: f32) -> f32 {
  return 0.5 - 0.5 * cos(TAU * t / BREATH);
}

// Distance from the sun to a point in CSS px, in flare radii. The radius is scaled to the hero.
export fn flareDistance(params: Params, p: vec2f) -> f32 {
  let size = params.size / params.dpr;
  let radius = clamp(min(size.x, size.y) * 0.9, 300.0, 680.0);
  return length(p - params.flare / params.dpr) / radius;
}

// 1 in the open field, calmLevel well inside the box behind the hero copy.
export fn calm(params: Params, p: vec2f) -> f32 {
  let box = params.calm / params.dpr;
  let outside = max(max(box.x - p.x, p.x - box.z), max(box.y - p.y, p.y - box.w));
  return mix(params.calmLevel, 1.0, smoothstep(-24.0, 140.0, outside));
}

// The silver dot pattern at a point in CSS px, from the dots pass.
export fn dotIn(dotMap: texture_2d<f32>, origin: vec2i, dpr: f32, p: vec2f) -> vec3f {
  let g = gridOf(p);
  let corner = floor(g);
  let cell = textureLoad(dotMap, vec2i(corner) - origin, 0);
  return cell.r * mix(SILVER_DARK, SILVER_LIGHT, cell.g) * dotCover(g - (corner + 0.5), cell.a, dpr);
}

// The same dots through frosted glass, as brightness. Each is blurred by `soft` cells, and the glass's
// rough face moves it by up to `rough` cells, differently at each pixel, which breaks it into fine
// grain. Both must stay under half a cell: only the nearest dots are read, and a wider blur melts the
// dots together into smoke.
export fn frostedDots(dotMap: texture_2d<f32>, origin: vec2i, p: vec2f, soft: f32, rough: f32, noise: vec2f) -> f32 {
  let g = gridOf(p) + (noise - 0.5) * 2.0 * rough;
  let first = floor(g - 0.5);
  var light = 0.0;
  for (var i = 0; i < 4; i++) {
    let corner = first + vec2f(f32(i & 1), f32(i >> 1));
    let cell = textureLoad(dotMap, vec2i(corner) - origin, 0);
    let area = cell.a * cell.a;
    let spread = 2.0 * soft * soft + area;
    let away = g - (corner + 0.5);
    light += cell.r * area / spread * exp(-dot(away, away) / spread);
  }
  return light;
}

// The field dissolves into the page above the fact strip and, beside the copy, at the far edges.
export fn fade(params: Params, uv: vec2f) -> f32 {
  if (params.stacked > 0.5) { return 1.0 - saturate((uv.y - 0.75) / 0.21); }
  let out = length((uv - vec2f(0.5, 0.42)) / vec2f(1.5, 1.1));
  return (1.0 - saturate((uv.y - 0.6) / 0.32)) * (1.0 - saturate((out - 0.45) / 0.4));
}

// The rays off the dock's outline at a point in CSS px. `area` is what the pass covers: left, top,
// width, height. They have faded out by its edge.
export fn raysAt(lightMap: texture_2d<f32>, linear: sampler, area: vec4f, p: vec2f) -> f32 {
  let at = (p - area.xy) / area.zw;
  if (any(at < vec2f(0.0)) || any(at > vec2f(1.0))) { return 0.0; }
  return textureSampleLevel(lightMap, linear, at, 0.0).r;
}
