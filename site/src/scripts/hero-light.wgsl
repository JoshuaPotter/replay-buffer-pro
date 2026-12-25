// The light that shines past the hero's glass panels, in its own small pass, as stage-light.wgsl does for the
// footer's letters: the lamp lights the outline, which throws rays away from it, and the lamp itself
// stays out of sight. All lengths are CSS px.
import { panelLamp, lampReach } from "./glass.wgsl";
import { boxField } from "./hero-shapes.wgsl";

struct Light {
  area: vec4f,  // what this pass covers: left, top, width, height
  panels: array<vec4f, 2>, // the glass; no width when unused
  radii: vec2f, // of their corners
  lamp: vec2f,
  em: f32,
}
@group(0) @binding(0) var<uniform> light: Light;

const STEPS = 24;
const LENGTH = 2.0;    // longest ray in em
const OUTLINE = 0.017; // half width of the lit outline in em

// Distance to the nearest panel's outline.
fn outlineAt(p: vec2f) -> f32 {
  let first = boxField(p, light.panels[0], light.radii.x).x;
  if (light.panels[1].z <= 0.0) { return first; }
  let second = boxField(p, light.panels[1], light.radii.y).x;
  return select(second, first, abs(first) < abs(second));
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = light.area.xy + uv * light.area.zw;
  let em = light.em;
  let to = light.lamp - p;
  let far = length(to) / em;
  if (far > 4.0) { return vec4f(0.0); } // too far from the lamp for its rays to show
  let reach = min(far, LENGTH);
  let ray = to / max(far, 0.001) * reach;

  // Walk toward the lamp and add up the lit outline on the way. The steps grow with the distance, and
  // the outline widens and dims to match, so it never falls between two steps and shows as a band.
  var rays = 0.0;
  for (var i = 0; i < STEPS; i++) {
    let s = (f32(i) + 0.5) / f32(STEPS);
    let q = p + ray * s * s;
    let stride = reach * 2.0 * s / f32(STEPS);
    let width = OUTLINE + stride * 0.52;
    let d = outlineAt(q) / em / width;
    rays += exp(-d * d) * OUTLINE / width * stride * exp(-s * s * reach * 2.2) * lampReach(panelLamp(light.lamp, em), q);
  }
  // Raising the contrast thins the haze. Nothing is left where the pass ends.
  let rim = min(uv, 1.0 - uv) * light.area.zw;
  return vec4f(pow(rays * 3.25, 1.35) * 0.32 * smoothstep(0.0, 60.0, min(rim.x, rim.y)), 0.0, 0.0, 1.0);
}
