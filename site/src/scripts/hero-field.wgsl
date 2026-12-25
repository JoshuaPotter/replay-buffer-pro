// The homepage hero's halftone field: soft, wispy clouds drifting left to right, drawn as small
// silver dots and lit by a gently breathing sun behind the dock, with a slow metallic sheen
// sweeping across where the light is strongest. Brightness sets how many dots light, not how big
// they are, so the clouds read as soft clusters of grain. hero-dock.wgsl draws the dock over it.
import { saturate } from "@vgpu/wgsl-std/math";
import { SILVER } from "./glass.wgsl";
import { Params, breath, flareDistance, calm, dotIn, fade, raysAt, STRENGTH } from "./hero-common.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl
@group(0) @binding(2) var<uniform> rayArea: vec4f; // what lightMap covers: left, top, width, height
@group(0) @binding(3) var lightMap: texture_2d<f32>; // rays off the dock's outline, from hero-light.wgsl
@group(0) @binding(4) var linear: sampler;

fn within(p: vec2f, box: vec4f) -> bool {
  return all(p > box.xy) && all(p < box.zw);
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size / params.dpr; // CSS px
  if (within(p, params.covered) || within(p, params.under)) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  // A faint continuous glow under the dots, so the core radiates rather than just tiles.
  let rp = flareDistance(params, p);
  var light = dotIn(dotMap, params.origin, params.dpr, p);
  // Past the sun's radius there is nothing left of it to show.
  if (rp < 1.0) {
    light += SILVER * (pow(saturate(1.0 - rp), 3.0) * 0.045 + exp(-rp * rp * 20.0) * 0.03) * (0.85 + 0.3 * breath(params.time)) * calm(params, p);
  }
  let rays = 1.0 - exp(-raysAt(lightMap, linear, rayArea, p));
  return vec4f(SILVER * rays * params.reveal + light * STRENGTH * fade(params, uv) * params.reveal, 1.0);
}
