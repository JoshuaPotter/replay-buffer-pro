// The light that shines past the hero's glass panels, in its own small pass, as stage-light.wgsl does for the
// footer's letters: the lamp lights the outline, which throws rays away from it, and the lamp itself
// stays out of sight. All lengths are CSS px.
import { panelLamp, RAY_REACH, RAY_STEPS, rayContrast, rayLight, rayStep } from "./glass.wgsl";
import { boxField } from "./hero-shapes.wgsl";

struct Light {
  area: vec4f,  // what this pass covers: left, top, width, height
  panels: array<vec4f, 2>, // the glass; no width when unused
  radii: vec2f, // of their corners
  lamp: vec2f,
  em: f32,
}
@group(0) @binding(0) var<uniform> light: Light;

// Distance to the nearest panel's outline.
fn outlineAt(p: vec2f) -> f32 {
  let first = boxField(p, light.panels[0], light.radii.x).x;
  if (light.panels[1].z <= 0.0) { return first; }
  let second = boxField(p, light.panels[1], light.radii.y).x;
  return select(second, first, abs(first) < abs(second));
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = light.area.xy + uv * light.area.zw;
  let lamp = panelLamp(light.lamp, light.em);
  if (distance(p, lamp.at) > RAY_REACH * lamp.em) { return vec4f(0.0); }
  var rays = 0.0;
  for (var i = 0; i < RAY_STEPS; i++) {
    let step = rayStep(lamp, p, i);
    rays += rayLight(lamp, step, outlineAt(step.at));
  }
  // Nothing is left where the pass ends.
  let rim = min(uv, 1.0 - uv) * light.area.zw;
  return vec4f(rayContrast(rays) * 0.32 * smoothstep(0.0, 60.0, min(rim.x, rim.y)), 0.0, 0.0, 1.0);
}
