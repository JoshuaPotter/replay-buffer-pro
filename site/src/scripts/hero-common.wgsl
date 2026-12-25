// What the hero's shaders share: the dots (hero-dots.wgsl), the field (hero-field.wgsl) and the dock
// on it (hero-dock.wgsl).
import { saturate } from "@vgpu/wgsl-std/math";
import { CELL, gridOf, dotCover } from "./halftone.wgsl";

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
  return dotThrough(dotMap, origin, dpr, p, vec2f(0.0), 1.0);
}

// The same through a lens that magnifies by 1 / `squeeze` along `axis`. The dots move apart but stay
// round, instead of smearing.
export fn dotThrough(dotMap: texture_2d<f32>, origin: vec2i, dpr: f32, p: vec2f, axis: vec2f, squeeze: f32) -> vec3f {
  let g = gridOf(p);
  let corner = floor(g);
  let cell = textureLoad(dotMap, vec2i(corner) - origin, 0);
  let local = g - (corner + 0.5);
  let along = gridOf(axis) * CELL;
  return cell.rgb * dotCover(local + along * dot(local, along) * (1.0 / squeeze - 1.0), cell.a, dpr);
}

// The field dissolves into the page above the fact strip and, beside the copy, at the far edges.
export fn fade(params: Params, uv: vec2f) -> f32 {
  if (params.stacked > 0.5) { return 1.0 - saturate((uv.y - 0.75) / 0.21); }
  let out = length((uv - vec2f(0.5, 0.42)) / vec2f(1.5, 1.1));
  return (1.0 - saturate((uv.y - 0.6) / 0.32)) * (1.0 - saturate((out - 0.45) / 0.4));
}

// The clouds behind frosted glass, 0..1: the dots' tone without the dots. A dot's colour doesn't
// depend on whether it's lit, so it is smooth from cell to cell.
export fn frosted(dotMap: texture_2d<f32>, origin: vec2i, p: vec2f) -> f32 {
  let g = gridOf(p) - 0.5;
  let c = vec2i(floor(g)) - origin;
  let f = fract(g);
  let top = mix(textureLoad(dotMap, c, 0).g, textureLoad(dotMap, c + vec2i(1, 0), 0).g, f.x);
  let low = mix(textureLoad(dotMap, c + vec2i(0, 1), 0).g, textureLoad(dotMap, c + vec2i(1, 1), 0).g, f.x);
  return saturate((mix(top, low, f.y) - 0.27) / 0.46);
}
