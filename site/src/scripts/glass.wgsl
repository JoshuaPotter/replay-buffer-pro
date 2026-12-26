// The site's glass: dark, clear and bevelled, lit by a lamp that is never drawn. The footer's letters
// (stage-wordmark.wgsl) and the hero's release button (release-pill.wgsl) are made of it. All lengths
// are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";

export const SILVER = vec3f(0.9, 0.94, 1.0);
const LAMP = 0.55;      // lamp radius in em
const INNER = 0.2;      // radius of its inner ring in em
const LAMP_POWER = 0.315;

// Two rings of light, one inside the other, or a single soft spot. Everything about the lamp scales
// with its em.
export struct Lamp {
  at: vec2f,
  em: f32,    // the letters' font size in the footer
  spot: bool, // a spot, which leaves the glass one soft highlight where the rings leave several
  power: f32, // how strong all the light on the glass is, 1 in the footer
  top: f32,   // how much of the soft light from overhead there is besides, 1 in the footer
}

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

// One curve from the edge to the middle, for glass with no flat face: `x` is 1 only in the middle. It
// levels out so gently that no line shows where the bend ends, and bends the light little enough that
// the lamp's pool stays whole across it. Its edge takes less of the sheen, which would sit on it alone.
export fn domed(x: f32, inward: vec2f, em: f32) -> Facet {
  let fall = (1.0 - x) * (1.0 - x);
  let n = normalize(vec3f(-inward * fall * 1.6, 1.0));
  return Facet(n, -n.xy * em * 0.1, 1.0 - fall * 0.25);
}

// The lamp as the glass sees it: a soft ring and the bloom around it, with a fainter inner ring and a
// glow in the middle, so glass right behind the pointer is lit too. The spot is one pool of light.
fn lampLight(lamp: Lamp, p: vec2f) -> f32 {
  let r = length(p - lamp.at) / lamp.em;
  if (lamp.spot) { return LAMP_POWER * (0.6 * exp(-r * r * 2.2) + 0.16 * exp(-r * 1.1)); }
  let d = abs(r - LAMP) / LAMP;
  let i = abs(r - INNER) / LAMP;
  let outer = 0.95 * exp(-d * d * 60.0) + exp(-d * 7.0) * 0.34 + exp(-d * 1.9) * 0.1;
  let inner = 0.6 * exp(-i * i * 60.0) + 0.22 * exp(-r * r * 9.0);
  return LAMP_POWER * (outer + inner);
}

// How brightly the lamp lights an outline at `p`.
export fn lampReach(lamp: Lamp, p: vec2f) -> f32 {
  let away = (p - lamp.at) / lamp.em;
  let fall = 1.0 + dot(away, away) * 0.9;
  return 1.0 / (fall * fall);
}

// The highlight one ring leaves on the glass, and how strongly it reaches this point. A ring is a
// long curve, so both come from its nearest point. The spot is a ring of no radius,
// and its highlight is wider and fainter, to melt into its pool of light.
fn glint(lamp: Lamp, p: vec2f, n: vec3f, radius: f32) -> vec2f {
  let away = p - lamp.at;
  let nearest = lamp.at + away / max(length(away), 0.001) * radius * lamp.em;
  let to = vec3f(nearest - p, lamp.em * 0.45);
  let reach = LAMP_POWER / (1.0 + dot(to, to) / (lamp.em * lamp.em * 1.4));
  let facing = saturate(dot(n, normalize(normalize(to) + vec3f(0.0, 0.0, 1.0))));
  let spec = select(pow(facing, 48.0), 0.5 * pow(facing, 10.0), lamp.spot);
  return vec2f(spec * reach, reach);
}

// The glass's colour at `p`, `d` px in from its edge. `sheenAt` is where on the slow glint that
// crosses the faces it lies, and `behind` is how bright what shows through it is.
export fn glassLight(lamp: Lamp, p: vec2f, d: f32, facet: Facet, sheenAt: vec2f, time: f32, behind: f32) -> vec3f {
  let n = facet.n;
  var through: vec3f;
  if (facet.x < 1.0) {
    // Refract the light behind, a little more for blue than for red.
    through = vec3f(lampLight(lamp, p + facet.bend * 0.88), lampLight(lamp, p + facet.bend), lampLight(lamp, p + facet.bend * 1.12));
  } else {
    // The flat faces look straight out and bend nothing, so they need the lamp only once.
    through = vec3f(lampLight(lamp, p));
  }

  let main = glint(lamp, p, n, select(LAMP, 0.0, lamp.spot));
  var lampSpec = main.x;
  if (!lamp.spot) { lampSpec += 0.6 * glint(lamp, p, n, INNER).x; }
  // A soft light overhead catches the top edges.
  let topSpec = pow(saturate(dot(n, normalize(vec3f(0.12, -0.75, 0.65)))), 14.0);
  // A slow glint across the faces, like the hero's sheen.
  let sheen = pow(0.5 + 0.5 * sin(dot(sheenAt, vec2f(0.0042, 0.0021)) - time * 0.35), 24.0);
  let rim = 1.0 - smoothstep(0.0, 1.6, d);

  // Where refracted light and highlight overlap, roll off instead of clipping to white.
  var lit = through * 0.9 + lampSpec * 1.5;
  lit = lit / (1.0 + 0.6 * lit);
  let light = lit + topSpec * 0.42 * lamp.top + sheen * (0.08 + 0.3 * (1.0 - facet.x)) + rim * 0.5 * main.y;
  return SILVER * (0.075 + behind + rim * 0.24 + light * lamp.power);
}

// How the rays off a lit outline are gathered, for the footer's letters: a walk from each point toward the lamp that adds up the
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
  return pow(rays * 3.25, 1.35) * 0.5;
}

// The light on and around an edge `d` px away: the rays over a point (the button has none), and the fine bright line the
// lamp draws along the outlines near it.
export fn edgeLight(lamp: Lamp, p: vec2f, d: f32, rays: f32) -> vec3f {
  var line = 0.0;
  if (abs(d) < 2.5) { line = exp(-d * d * 1.1) * lampReach(lamp, p); }
  return SILVER * (1.0 - exp(-(rays + line * 0.375) * lamp.power));
}
