// What the release button's glass needs that is soft, in its own small pass: the rays the lamp throws
// off its outline, as stage-light.wgsl does for the footer's letters (red), and the hero's clouds
// behind it (green). All lengths are CSS px.
import { RAY_REACH, RAY_STEPS, rayContrast, rayLight, rayStep } from "./glass.wgsl";
import { clouds } from "./halftone.wgsl";
import { Params, pillField, pillLamp } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;

// The button is one outline where the wordmark has many, each adding its rays, so its own are stronger.
const RAY_GAIN = 1.7;

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let lamp = pillLamp(params);
  var rays = 0.0;
  if (distance(p, lamp.at) < RAY_REACH * lamp.em) {
    for (var i = 0; i < RAY_STEPS; i++) {
      let step = rayStep(lamp, p, i);
      rays += rayLight(lamp, step, pillField(params.pill, step.at).x);
    }
    // Nothing is left where the canvas ends.
    let rim = min(p, params.size - p);
    rays = rayContrast(rays) * RAY_GAIN * smoothstep(0.0, lamp.em * 0.8, min(rim.x, rim.y));
  }
  // The noise costs more than the rays, so only where the glass can show it.
  var cloud = 0.0;
  if (pillField(params.pill, p).x > -4.0) { cloud = clouds(params.page + p, params.time); }
  return vec4f(rays, cloud, 0.0, 1.0);
}
