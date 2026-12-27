// The site's glass: dark, clear and bevelled, lit by a lamp that is never drawn. The footer's letters
// (stage-wordmark.wgsl), the hero's release button (release-pill.wgsl) and the panels of its plugin demo
// (hero-dock.wgsl) are made of it. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";

export const SILVER = vec3f(0.9, 0.94, 1.0);
const LAMP_POWER = 0.315;

// Two rings of light, one inside the other. Everything about the lamp scales with its em.
export struct Lamp {
  at: vec2f,
  em: f32,     // the letters' font size in the footer
  ring: f32,   // radius of its outer ring in em
  width: f32,  // how wide both rings' light is, in em
  inner: f32,  // radius of its inner ring in em
}

export fn letterLamp(at: vec2f, em: f32) -> Lamp { return Lamp(at, em, 0.55, 0.071, 0.2); }

// Smaller and softer, for a panel.
export fn panelLamp(at: vec2f, em: f32) -> Lamp { return Lamp(at, em, 0.3375, 0.095, 0.15); }

// The glass's surface at a point.
export struct Facet {
  n: vec3f,
  bend: vec2f, // how far off the light through it comes from
  x: f32,      // 0 at the edge, 1 from where the face is flat
}

export const FLAT = Facet(vec3f(0.0, 0.0, 1.0), vec2f(0.0), 1.0);

// A rounded bevel: steep at the edge, flat at `x` = 1. `inward` points away from the edge.
export fn bevelled(x: f32, inward: vec2f, em: f32) -> Facet {
  let slope = (1.0 - x) / sqrt(max(1.0 - (1.0 - x) * (1.0 - x), 0.04));
  let n = normalize(vec3f(-inward * slope, 1.0));
  return Facet(n, -n.xy * em * 0.3, x);
}

// The same for a panel, easing into the flat face, so the bent light leaves no line where the bevel ends.
export fn softBevelled(x: f32, inward: vec2f, em: f32) -> Facet {
  let left = 1.0 - saturate(x);
  if (left <= 0.0) { return FLAT; }
  return bevelled(1.0 - left * left, inward, em);
}

// The lamp as the glass sees it: a soft ring and the bloom around it, with a fainter inner ring and a
// glow in the middle, so glass right behind the pointer is lit too.
fn lampLight(lamp: Lamp, p: vec2f) -> f32 {
  let r = length(p - lamp.at) / lamp.em;
  let d = abs(r - lamp.ring) / lamp.ring;
  let w = (r - lamp.ring) / lamp.width;
  let i = (r - lamp.inner) / lamp.width;
  let outer = 0.95 * exp(-w * w) + exp(-d * 7.0) * 0.34 + exp(-d * 1.9) * 0.1;
  let inner = 0.6 * exp(-i * i) + 0.22 * exp(-r * r * 9.0);
  return LAMP_POWER * (outer + inner);
}

// The lamp's light through glass that bends it by `bend`, its colours split by `split` of that.
fn refracted(lamp: Lamp, p: vec2f, bend: vec2f, split: f32) -> vec3f {
  return vec3f(lampLight(lamp, p + bend * (1.0 - split)), lampLight(lamp, p + bend), lampLight(lamp, p + bend * (1.0 + split)));
}

// Rolls bright light off instead of clipping it to white.
fn rollOff(light: vec3f) -> vec3f {
  return light / (1.0 + 0.6 * light);
}

// How brightly the lamp lights an outline at `p`.
export fn lampReach(lamp: Lamp, p: vec2f) -> f32 {
  let away = (p - lamp.at) / lamp.em;
  let fall = 1.0 + dot(away, away) * 0.9;
  return 1.0 / (fall * fall);
}

// The highlight one ring leaves on the glass, and how strongly it reaches this point. A ring is a
// long curve, so both come from its nearest point.
fn glint(lamp: Lamp, p: vec2f, n: vec3f, radius: f32) -> vec2f {
  let away = p - lamp.at;
  let nearest = lamp.at + away / max(length(away), 0.001) * radius * lamp.em;
  let to = vec3f(nearest - p, lamp.em * 0.45);
  let reach = LAMP_POWER / (1.0 + dot(to, to) / (lamp.em * lamp.em * 1.4));
  return vec2f(pow(saturate(dot(n, normalize(normalize(to) + vec3f(0.0, 0.0, 1.0)))), 48.0) * reach, reach);
}

// The colour of the footer's letters at `p`, `d` px in from an edge. `behind` is how bright what shows
// through them is.
export fn glassLight(lamp: Lamp, p: vec2f, d: f32, facet: Facet, time: f32, behind: f32) -> vec3f {
  let n = facet.n;
  var through: vec3f;
  if (facet.x < 1.0) {
    // Refract the light behind, a little more for blue than for red.
    through = refracted(lamp, p, facet.bend, 0.12);
  } else {
    // The flat faces look straight out and bend nothing, so they need the lamp only once.
    through = vec3f(lampLight(lamp, p));
  }

  let ring = glint(lamp, p, n, lamp.ring);
  let lampSpec = ring.x + 0.6 * glint(lamp, p, n, lamp.inner).x;
  // A soft light overhead catches the top edges.
  let topSpec = pow(saturate(dot(n, normalize(vec3f(0.12, -0.75, 0.65)))), 14.0);
  // A slow glint across the faces, like the hero's sheen.
  let sheen = pow(0.5 + 0.5 * sin(dot(p, vec2f(0.0042, 0.0021)) - time * 0.35), 24.0);
  let rim = 1.0 - smoothstep(0.0, 1.6, d);

  let lit = rollOff(through * 0.9 + lampSpec * 1.5);
  return SILVER * (0.075 + behind + lit
    + topSpec * 0.42 + sheen * (0.08 + 0.3 * (1.0 - facet.x)) + rim * (0.24 + 0.5 * ring.y));
}

// The same for a panel, which has text on it. It shows the lamp only where its bevel bends it, and more
// faintly, with no glint or sheen to distract. Its edges are all there is to show the split in the
// colours, so there they split further.
export fn panelLight(lamp: Lamp, p: vec2f, d: f32, facet: Facet, behind: f32) -> vec3f {
  if (facet.x >= 1.0) { return SILVER * (0.075 + behind); }
  // Falls faster than the bevel, so the lamp's light is gone before that ends and leaves no second band.
  let shown = pow(1.0 - facet.x, 1.5) * 0.45;
  let lit = rollOff(refracted(lamp, p, facet.bend, 0.2) * shown * 0.9);
  var rim = 0.0;
  if (d < 1.6) {
    rim = (1.0 - smoothstep(0.0, 1.6, d)) * (0.16 + 0.25 * glint(lamp, p, facet.n, lamp.ring).y);
  }
  return SILVER * (0.075 + behind + lit + rim);
}

// How the rays off a lit outline are gathered: a walk from each point toward the lamp that adds up the
// outlines on the way. The steps grow with the distance, and the outlines widen and dim to match, so
// none falls between two steps and shows as a band.
export const RAY_STEPS = 24;
export const RAY_REACH = 4.0; // farther from the lamp than this, in em, no rays show
const RAY_LENGTH = 2.0;       // longest ray in em
const OUTLINE = 0.017;        // half width of a lit outline in em

// Step `i` of the walk from `p`: where it is, and what `rayLight` needs.
export struct RayStep {
  at: vec2f,
  s: f32,
  reach: f32,
}

export fn rayStep(lamp: Lamp, p: vec2f, i: i32) -> RayStep {
  let to = lamp.at - p;
  let far = length(to) / lamp.em;
  let reach = min(far, RAY_LENGTH);
  let s = (f32(i) + 0.5) / f32(RAY_STEPS);
  return RayStep(p + to / max(far, 0.001) * reach * s * s, s, reach);
}

// What an outline `d` px from the step adds.
export fn rayLight(lamp: Lamp, step: RayStep, d: f32) -> f32 {
  let stride = step.reach * 2.0 * step.s / f32(RAY_STEPS);
  let width = OUTLINE + stride * 0.52;
  let off = d / lamp.em / width;
  return exp(-off * off) * OUTLINE / width * stride * exp(-step.s * step.s * step.reach * 2.2) * lampReach(lamp, step.at);
}

// Raising the contrast thins the haze between the beams; a higher power clears it.
export fn rayContrast(rays: f32) -> f32 {
  return pow(rays * 3.25, 1.35);
}

// The light on and around an edge `d` px away: the rays over a point, and the fine bright line, `line`
// strong, that the lamp draws along the outlines near it.
export fn edgeLight(lamp: Lamp, p: vec2f, d: f32, rays: f32, line: f32) -> vec3f {
  var light = rays;
  if (abs(d) < 2.5) { light += line * exp(-d * d * 1.1) * lampReach(lamp, p); }
  return SILVER * (1.0 - exp(-light));
}
