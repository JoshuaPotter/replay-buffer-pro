// The homepage hero's halftone field: soft, wispy clouds drifting left to right, drawn as small
// silver dots and lit by a gently breathing sun behind the dock, with a slow metallic sheen
// sweeping across where the light is strongest. Brightness sets how many dots light, not how big
// they are, so the clouds read as soft clusters of grain. hero-dock.wgsl draws the dock over it.
import { saturate } from "@vgpu/wgsl-std/math";
import { Params, breath, flareDistance, calm, dotIn } from "./hero-common.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl

const STRENGTH = 0.6; // of the whole field, under the copy

// The field dissolves into the page above the fact strip and, beside the copy, at the far edges.
fn fade(uv: vec2f) -> f32 {
  if (params.stacked > 0.5) { return 1.0 - saturate((uv.y - 0.75) / 0.21); }
  let out = length((uv - vec2f(0.5, 0.42)) / vec2f(1.5, 1.1));
  return (1.0 - saturate((uv.y - 0.6) / 0.32)) * (1.0 - saturate((out - 0.45) / 0.4));
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size / params.dpr; // CSS px
  if (all(p > params.covered.xy) && all(p < params.covered.zw)) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  // A faint continuous glow under the dots, so the core radiates rather than just tiles.
  let rp = flareDistance(params, p);
  let glow = vec3f(0.9, 0.94, 1.0) * (pow(saturate(1.0 - rp), 3.0) * 0.045 + exp(-rp * rp * 20.0) * 0.03) * (0.85 + 0.3 * breath(params.time)) * calm(params, p);
  return vec4f((dotIn(dotMap, params.origin, params.dpr, p) + glow) * STRENGTH * fade(uv) * params.reveal, 1.0);
}
