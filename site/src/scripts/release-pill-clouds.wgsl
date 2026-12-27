// What shows through the release button's frosted glass: the light of the hero's clouds, in a pass with
// so few texels that only a soft glow is left of them. All lengths are CSS px.
import { clouds } from "./halftone.wgsl";
import { Params } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;

const LIGHT = 0.6; // of the clouds in the open field, near the hero's flare

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let lum = clouds(params.page + uv * params.size, params.time) * LIGHT;
  return vec4f(lum * mix(0.3, 0.75, lum), 0.0, 0.0, 1.0);
}
