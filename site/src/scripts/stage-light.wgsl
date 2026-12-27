// The light that shines past the footer's letters, in its own small pass: it's soft, so one texel per
// few CSS px is plenty. The lamp lights the letters' outlines, and each outline throws rays away from
// it. Nothing is drawn between the lamp and the letters, so the lamp stays out of sight. After vgpu's
// Next.js Flare example, with the letters' distance field in place of its rim and blur passes.
// All lengths are CSS px.
import { letterLamp, RAY_REACH, RAY_STEPS, rayContrast, rayLight, rayStep } from "./glass.wgsl";
import { edgeDistance, Letters } from "./stage-letters.wgsl";

struct Params {
  size: vec2f, // canvas size
  lamp: vec2f, // lamp centre
}
@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> letters: Letters;
@group(0) @binding(2) var glyphs: texture_2d<f32>; // distance to the letter edge in em, positive inside
@group(0) @binding(3) var linear: sampler;

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let lamp = letterLamp(params.lamp, letters.em);
  if (distance(p, lamp.at) > RAY_REACH * lamp.em) { return vec4f(0.0); }
  var rays = 0.0;
  for (var i = 0; i < RAY_STEPS; i++) {
    let step = rayStep(lamp, p, i);
    rays += rayLight(lamp, step, edgeDistance(glyphs, linear, letters, step.at));
  }
  // Fade in below the top edge, where the canvas meets the flat footer.
  return vec4f(rayContrast(rays) * 0.5 * smoothstep(0.0, letters.em * 0.35, p.y), 0.0, 0.0, 1.0);
}
