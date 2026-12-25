// A saved clip's particles are dots of the hero's wave: each one leaves its place in the grid, flies
// to the clip's row, and the wave closes the gap behind it. The dots pass (hero-dots.wgsl) needs to
// know which are gone, and hero-sparks.wgsl where they are, so both ask here. A dot's whole flight
// follows from its cell and the time since the press, so nothing is simulated. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { SHEET_RADIUS, boxField } from "./hero-shapes.wgsl";

export struct Burst {
  dock: vec4f,    // the panel: left, top, width, height
  chip: vec4f,    // where the clip's row appears
  age: f32,       // seconds since the press
  seed: f32,
  reach: f32,     // how far from the dock dots are taken, 0 when there is no burst
}

// A dot on its way.
export struct Mote {
  start: vec2f,  // its place in the wave
  random: vec2f,
  left: f32,     // when it leaves, in seconds after the press
  radius: f32,   // in cells
  tone: f32,     // its brightness in the wave
  unused: f32,
}

const SPREAD = 0.3;  // seconds from the first dot leaving to the last
const REFILL = 1.0;  // seconds until the wave starts to close

export fn cellRandom(cell: vec2i, seed: f32) -> vec2f {
  let h = pcg2d(bitcast<vec2u>(cell) + vec2u(u32(seed) * 977u, 31u));
  return vec2f(unitFloat(h.x), unitFloat(h.y));
}

// When the dot of a cell leaves, in seconds after the press, or -1 if it stays. The nearest go first,
// so the gap opens outward from the dock.
export fn leaves(burst: Burst, cell: vec2i, centre: vec2f) -> f32 {
  let out = boxField(centre, burst.dock, SHEET_RADIUS).x / burst.reach;
  if (out < 0.0 || out > 1.0) { return -1.0; }
  let r = cellRandom(cell, burst.seed);
  // Nearly all of them beside the dock, fewer and fewer further out.
  if (r.x > 1.05 - out * out) { return -1.0; }
  return (out * 0.75 + r.y * 0.25) * SPREAD;
}

// How much of a cell's dot is in its place, 0..1.
export fn presence(burst: Burst, cell: vec2i, centre: vec2f) -> f32 {
  if (burst.reach <= 0.0) { return 1.0; }
  let left = leaves(burst, cell, centre);
  if (left < 0.0 || burst.age < left) { return 1.0; }
  // The last to leave are the first to be replaced, so the gap closes inward.
  return saturate((burst.age - REFILL - (SPREAD - left) * 1.6) / 0.6);
}
