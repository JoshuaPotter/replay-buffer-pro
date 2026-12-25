// The dots a saved clip draws out of the wave, on their way to the clip's row. One instance per cell
// of the grid around the dock; cells whose dot stays, or isn't lit, collapse to nothing.
import { saturate } from "@vgpu/wgsl-std/math";
import { Params, fade } from "./hero-common.wgsl";
import { CELL, cellDot, SILVER_LIGHT } from "./halftone.wgsl";
import { Burst, cellRandom, leaves } from "./hero-burst.wgsl";
import { boxField } from "./hero-shapes.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> burst: Burst;
@group(0) @binding(2) var<uniform> cells: vec4i; // the first cell to look at, and how many each way
@group(0) @binding(3) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl

const FLIGHT = 0.6; // seconds each dot flies

struct Spark {
  @builtin(position) position: vec4f,
  @location(0) local: vec2f,
  @location(1) at: vec2f,
  @location(2) @interpolate(flat) colour: vec3f,
  @location(3) @interpolate(flat) radius: f32,
}

@vertex fn vs_main(@builtin(vertex_index) vi: u32, @builtin(instance_index) i: u32) -> Spark {
  var out: Spark;
  out.position = vec4f(2.0, 2.0, 0.0, 1.0);
  let cell = cells.xy + vec2i(i32(i) % cells.z, i32(i) / cells.z);
  let start = cellDot(vec2f(cell)).centre;
  let left = leaves(burst, cell, start);
  let t = saturate((burst.age - left) / FLIGHT);
  if (left < 0.0 || t <= 0.0 || t >= 1.0) { return out; }
  let texel = cell - params.origin;
  if (any(texel < vec2i(0)) || any(texel >= vec2i(textureDimensions(dotMap)))) { return out; }
  let source = textureLoad(dotMap, texel, 0);
  // The dots pass marks a dot in flight by a radius below -1.
  let radius = -1.0 - source.a;
  if (radius < 0.02) { return out; }

  let r = cellRandom(cell, burst.seed + 1.0);
  // To the ends of the row, where the light runs round it.
  let side = select(0.0, 1.0, start.x > burst.chip.x + burst.chip.z * 0.5);
  let end = burst.chip.xy + burst.chip.zw * vec2f(side, r.x);
  // Out and around the dock's side, then in.
  let hip = mix(burst.dock.x - 60.0, burst.dock.x + burst.dock.z + 60.0, side) + (r.y - 0.5) * 60.0;
  let bow = vec2f(mix(start.x, hip, 0.7), mix(start.y, end.y, 0.7));
  let e = t * t * (2.2 - 1.2 * t);
  out.at = mix(mix(start, bow, e), mix(bow, end, e), e);

  // It leaves looking just as it did in the wave, and brightens on the way.
  let uv = start * params.dpr / params.size;
  let rest = source.rgb * 0.6 * fade(params, uv);
  out.colour = mix(rest, SILVER_LIGHT, smoothstep(0.05, 0.7, t) * (0.3 + 0.5 * r.x)) * (1.0 - smoothstep(0.7, 1.0, t));
  out.radius = mix(radius * CELL, 1.05, smoothstep(0.0, 0.5, t));
  out.local = (vec2f(f32(vi & 1u), f32(vi >> 1u)) * 2.0 - 1.0) * 2.5;
  out.at += out.local;
  let clip = out.at * params.dpr / params.size * 2.0 - 1.0;
  out.position = vec4f(clip.x, -clip.y, 0.0, 1.0);
  return out;
}

@fragment fn fs_main(in: Spark) -> @location(0) vec4f {
  let aa = 0.75 / params.dpr;
  let cover = 1.0 - smoothstep(in.radius - aa, in.radius + aa, length(in.local));
  // They pass behind the dock.
  let clear = smoothstep(-1.0, 1.0, boxField(in.at, burst.dock, 24.0).x);
  return vec4f(in.colour * cover * clear, 1.0);
}
