// The clouds behind the footer's wordmark, in their own small pass: they're smooth, so one texel per
// few CSS px is plenty. The stage shader samples the result.
import { clouds } from "./halftone.wgsl";

struct Params {
  size: vec2f, // canvas size in CSS px
  time: f32,   // seconds
}
@group(0) @binding(0) var<uniform> params: Params;

const SCALE = 1.2; // slightly smaller clouds than the hero's, to spread them over the wordmark's height

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  return vec4f(clouds(uv * params.size * SCALE, params.time * SCALE), 0.0, 0.0, 1.0);
}
