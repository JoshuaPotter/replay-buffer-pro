// The site's halftone: soft, wispy clouds drifting left to right, drawn as small silver dots.
// Brightness sets how many dots light, not how big they are, so the clouds read as soft clusters
// of grain. Shared by the hero's field and the footer's wordmark.
import { fbmSimplex2d, fbmSimplex3d } from "@vgpu/wgsl-std/noise/simplex";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { rotate2d } from "@vgpu/wgsl-std/math";

export const CELL = 3.5; // CSS px between dot centres; hero-field.ts has a copy
const DOT = 0.3;      // largest dot radius, in cells
export const ANGLE = 0.349;  // grid rotation, about 20 degrees; hero-field.ts has a copy
const DRIFT = 14.0;   // CSS px per second the clouds travel to the right
const EVOLVE = 0.025; // how fast the cloud shapes change

// Silver: cool grey in the shadows, brighter and nearly neutral in the highlights.
export const SILVER_DARK = vec3f(0.78, 0.82, 0.88);
export const SILVER_LIGHT = vec3f(0.96, 0.98, 1.0);

// Cloud density 0..1 at a point in CSS px. The noise is stretched wide so shapes read as
// long wisps, slides right with time, and slowly reshapes through the third noise axis.
export fn clouds(p: vec2f, t: f32) -> f32 {
  let q = (p - vec2f(t * DRIFT, 0.0)) / vec2f(520.0, 240.0);
  let warp = vec2f(
    fbmSimplex2d(q * 0.8 + vec2f(1.7, 9.2), 2, 2.0, 0.5),
    fbmSimplex2d(q * 0.8 + vec2f(8.3, 2.8), 2, 2.0, 0.5),
  );
  let w = q + warp * 0.6;
  let body = fbmSimplex3d(vec3f(w, t * EVOLVE), 5, 2.0, 0.5);
  // Softer detail along the drift frays the edges into wisps.
  let wisp = fbmSimplex2d(w * vec2f(2.0, 3.0) + vec2f(0.0, t * EVOLVE), 3, 2.0, 0.5);
  return smoothstep(-0.05, 0.45, body * 0.85 + wisp * 0.15);
}

// One dot of the grid.
export struct Dot {
  centre: vec2f, // CSS px
  local: vec2f,  // from its centre to the sampled point, in cells
  grain: f32,    // its own random brightness, 0..1
}

// A point in CSS px on the rotated grid, in cells.
export fn gridOf(p: vec2f) -> vec2f {
  return rotate2d(p, ANGLE) / CELL;
}

// The dot of the cell with its lower corner at `corner` on the grid, sampled at its centre.
export fn cellDot(corner: vec2f) -> Dot {
  let cell = corner + 0.5;
  var out: Dot;
  out.centre = rotate2d(cell * CELL, -ANGLE);
  out.grain = unitFloat(pcg2d(bitcast<vec2u>(vec2i(corner))).x);
  return out;
}

// The dot whose cell holds a point in CSS px.
export fn dotAt(p: vec2f) -> Dot {
  let g = gridOf(p);
  var out = cellDot(floor(g));
  out.local = g - (floor(g) + 0.5);
  return out;
}

// A dot's radius in cells, for the field's brightness at its centre.
export fn dotRadius(grain: f32, lum: f32) -> f32 {
  // Each dot lights at its own random brightness, so denser cloud means more dots.
  let threshold = grain * 0.9 + 0.05;
  let presence = smoothstep(threshold - 0.06, threshold + 0.06, lum);
  // Dots stay small; brighter areas only nudge them larger.
  return DOT * (0.6 + 0.4 * lum) * presence;
}

// How much of a dot covers a point `local` cells from its centre.
export fn dotCover(local: vec2f, radius: f32, dpr: f32) -> f32 {
  // Antialias over one device pixel.
  let aa = 0.75 / (CELL * dpr);
  return 1.0 - smoothstep(radius - aa, radius + aa, length(local));
}

// How much of the dot covers the point, for the field's brightness at its centre.
export fn dotMask(d: Dot, lum: f32, dpr: f32) -> f32 {
  return dotCover(d.local, dotRadius(d.grain, lum), dpr);
}
