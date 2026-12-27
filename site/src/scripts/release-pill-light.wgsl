// The light that shines past the release button, in its own small pass, as stage-light.wgsl does for the
// footer's letters: the lamp lights the outline, which throws rays away from it, and the lamp itself
// stays out of sight. All lengths are CSS px.
import { panelLamp, RAY_REACH, RAY_STEPS, rayContrast, rayLight, rayStep } from "./glass.wgsl";
import { Params, pillField } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let lamp = panelLamp(params.lamp, params.em);
  if (distance(p, lamp.at) > RAY_REACH * lamp.em) { return vec4f(0.0); }
  var rays = 0.0;
  for (var i = 0; i < RAY_STEPS; i++) {
    let step = rayStep(lamp, p, i);
    rays += rayLight(lamp, step, pillField(params.pill, step.at).x);
  }
  // Nothing is left where the canvas ends.
  let rim = min(uv, 1.0 - uv) * params.size;
  return vec4f(rayContrast(rays) * 0.32 * smoothstep(0.0, params.em * 0.25, min(rim.x, rim.y)), 0.0, 0.0, 1.0);
}
