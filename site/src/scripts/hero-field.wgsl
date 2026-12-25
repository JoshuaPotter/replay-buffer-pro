// The homepage hero's halftone field: soft, wispy clouds drifting left to right, drawn as small
// silver dots and lit by a gently breathing sun behind the dock, with a slow metallic sheen
// sweeping across where the light is strongest. Brightness sets how many dots light, not how big
// they are, so the clouds read as soft clusters of grain. hero-dock.wgsl draws the dock over it.
import { saturate } from "@vgpu/wgsl-std/math";
import { SILVER } from "./glass.wgsl";
import { Params, breath, flareDistance, calm, dotIn, fade } from "./hero-common.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl

const STRENGTH = 0.6; // of the whole field, under the copy

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size / params.dpr; // CSS px
  if (all(p > params.covered.xy) && all(p < params.covered.zw)) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  // A faint continuous glow under the dots, so the core radiates rather than just tiles.
  let rp = flareDistance(params, p);
  let glow = SILVER * (pow(saturate(1.0 - rp), 3.0) * 0.045 + exp(-rp * rp * 20.0) * 0.03) * (0.85 + 0.3 * breath(params.time)) * calm(params, p);
  return vec4f((dotIn(dotMap, params.origin, params.dpr, p) + glow) * STRENGTH * fade(params, uv) * params.reveal, 1.0);
}
