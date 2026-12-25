// The homepage hero's halftone field: soft, wispy clouds drifting left to right, drawn as small
// silver dots and lit by a gently breathing sun behind the dock, with a slow metallic sheen
// sweeping across where the light is strongest. Brightness sets how many dots light, not how big
// they are, so the clouds read as soft clusters of grain.
import { saturate } from "@vgpu/wgsl-std/math";
import { Params, breath, flareDistance, calm } from "./hero-common.wgsl";
import { gridOf, dotCover } from "./halftone.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl

// The silver dot pattern at a point in CSS px.
fn dots(p: vec2f) -> vec3f {
  let g = gridOf(p);
  let corner = floor(g);
  let cell = textureLoad(dotMap, vec2i(corner) - params.origin, 0);
  return cell.rgb * dotCover(g - (corner + 0.5), cell.a, params.dpr);
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let t = params.time;
  let p = uv * params.size / params.dpr; // CSS px
  let b = breath(t);
  let colour = dots(p);

  // A faint continuous glow under the dots, so the core radiates rather than just tiles.
  let rp = flareDistance(params, p);
  let glow = vec3f(0.9, 0.94, 1.0) * (pow(saturate(1.0 - rp), 3.0) * 0.045 + exp(-rp * rp * 20.0) * 0.03) * (0.85 + 0.3 * b) * calm(params, p);

  return vec4f(colour + glow, 1.0);
}
