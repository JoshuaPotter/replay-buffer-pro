// The particles of a saved clip: dots of the hero's wave that break off around the dock, swirl down
// behind it and gather into the new clip's row. Each one's path follows from its index and the
// burst's age, so nothing is simulated or stored. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { SILVER_DARK, SILVER_LIGHT } from "./halftone.wgsl";
import { FRAME, boxField } from "./hero-shapes.wgsl";

struct Burst {
  size: vec2f,  // canvas
  dpr: f32,
  age: f32,     // seconds since the press
  dock: vec4f,  // the panel: left, top, width, height
  chip: vec4f,  // where the clip's row appears
  seed: f32,
}
@group(0) @binding(0) var<uniform> burst: Burst;

const FLIGHT = 0.52;  // seconds each particle flies
const STAGGER = 0.3;  // spread of their starts
const DOT = 1.05;     // radius of the wave's dots

struct Spark {
  @builtin(position) position: vec4f,
  @location(0) local: vec2f,
  @location(1) at: vec2f,
  @location(2) light: f32,
}

fn random(i: u32, k: u32) -> vec2f {
  let h = pcg2d(vec2u(i * 7u + k, u32(burst.seed)));
  return vec2f(unitFloat(h.x), unitFloat(h.y));
}

@vertex fn vs_main(@builtin(vertex_index) vi: u32, @builtin(instance_index) i: u32) -> Spark {
  let a = random(i, 0u);
  let b = random(i, 1u);
  let c = random(i, 2u);
  let t = saturate((burst.age - b.x * STAGGER) / FLIGHT);

  // From a band around the dock, thinner toward the copy on its left.
  let half = burst.dock.zw * 0.5;
  let angle = a.x * 6.2831853;
  let dir = vec2f(cos(angle), sin(angle));
  let band = (24.0 + 190.0 * a.y * a.y) * select(1.0, 0.5, dir.x < 0.0);
  let start = burst.dock.xy + half + dir * (half * 1.12 + band);
  // To the ends of the row, where the light runs round it.
  let side = select(0.0, 1.0, start.x > burst.chip.x + burst.chip.z * 0.5);
  let end = burst.chip.xy + burst.chip.zw * vec2f(side, c.x);
  // Out and around the dock's side, then in.
  let bow = vec2f(mix(burst.dock.x - 70.0, burst.dock.x + burst.dock.z + 70.0, side) + (c.y - 0.5) * 60.0, mix(start.y, end.y, 0.75));
  let e = t * t * (2.2 - 1.2 * t);
  let at = mix(mix(start, bow, e), mix(bow, end, e), e);

  var out: Spark;
  out.local = vec2f(f32(vi & 1u), f32(vi >> 1u)) * 2.0 - 1.0;
  out.at = at + out.local * 2.5;
  out.light = smoothstep(0.0, 0.12, t) * (1.0 - smoothstep(0.94, 1.0, t)) * mix(0.45, 1.0, e) * (0.5 + 0.5 * b.y);
  // A dark particle collapses to nothing instead of being shaded.
  let clip = out.at / burst.size * 2.0 - 1.0;
  out.position = select(vec4f(clip.x, -clip.y, 0.0, 1.0), vec4f(2.0, 2.0, 0.0, 1.0), out.light <= 0.0);
  return out;
}

@fragment fn fs_main(in: Spark) -> @location(0) vec4f {
  let aa = 0.75 / burst.dpr;
  let cover = 1.0 - smoothstep(DOT - aa, DOT + aa, length(in.local * 2.5));
  // They pass behind the dock.
  let clear = smoothstep(FRAME - 1.0, FRAME + 1.0, boxField(in.at, burst.dock, 8.0).x);
  return vec4f(mix(SILVER_DARK, SILVER_LIGHT, in.light) * in.light * cover * clear, 1.0);
}
