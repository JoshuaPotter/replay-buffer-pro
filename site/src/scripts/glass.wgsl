// The site's glass: dark, clear and bevelled, lit by a lamp that is never drawn. The footer's letters
// (stage-wordmark.wgsl) and the hero's dock (hero-dock.wgsl) are made of it. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";

export const SILVER = vec3f(0.9, 0.94, 1.0);
const INNER = 0.2;      // radius of its inner ring in em
const LAMP_POWER = 0.315;

// Two rings of light, one inside the other.
export struct Lamp {
  at: vec2f,
  em: f32,     // its scale: the letters' font size in the footer
  ring: f32,   // radius of its outer ring in em
  width: f32,  // of that ring in em
}

export fn letterLamp(at: vec2f, em: f32) -> Lamp { return Lamp(at, em, 0.55, 0.071); }

// Smaller and softer, for the hero's panels.
export fn panelLamp(at: vec2f, em: f32) -> Lamp { return Lamp(at, em, 0.45, 0.095); }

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

// The lamp as the glass sees it: a soft ring and the bloom around it, with a fainter inner ring and a
// glow in the middle, so glass right behind the pointer is lit too.
fn lampLight(lamp: Lamp, p: vec2f) -> f32 {
  let r = length(p - lamp.at) / lamp.em;
  let d = abs(r - lamp.ring) / lamp.ring;
  let i = (r - INNER) / lamp.width;
  let w = (r - lamp.ring) / lamp.width;
  let outer = 0.95 * exp(-w * w) + exp(-d * 7.0) * 0.34 + exp(-d * 1.9) * 0.1;
  let inner = 0.6 * exp(-i * i) + 0.22 * exp(-r * r * 9.0);
  return LAMP_POWER * (outer + inner);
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

// The glass's colour, `d` px in from its edge. `behind` is the light showing through it, and `face`
// 1 for small pieces like letters or 0 for wide ones. A wide piece shows the lamp only where its
// bevel bends it, and more faintly: a glint on it would show as a bar along the edge.
export fn glassLight(lamp: Lamp, p: vec2f, d: f32, facet: Facet, time: f32, behind: f32, face: f32) -> vec3f {
  // A flat face that shows none of the lamp has only what is behind it.
  if (face == 0.0 && facet.x >= 1.0) { return SILVER * (0.075 + behind); }
  // A slow glint across the faces, like the hero's sheen. On wide pieces it would distract.
  let sheen = face * pow(0.5 + 0.5 * sin(dot(p, vec2f(0.0042, 0.0021)) - time * 0.35), 24.0);
  let n = facet.n;
  var through: vec3f;
  if (facet.x < 1.0) {
    // Refract the light behind, a little more for blue than for red. Wide pieces have only their edges
    // to show it, so there the colours split further.
    let bend = facet.bend;
    let split = mix(0.2, 0.12, face);
    through = vec3f(lampLight(lamp, p + bend * (1.0 - split)), lampLight(lamp, p + bend), lampLight(lamp, p + bend * (1.0 + split)));
  } else {
    // The flat faces look straight out and bend nothing, so they need the lamp only once.
    through = vec3f(lampLight(lamp, p));
  }
  // Falls faster than the bevel, so the lamp's light is gone before that ends and leaves no second band.
  let shown = mix(pow(1.0 - facet.x, 1.5), 1.0, face);
  through *= shown * mix(0.45, 1.0, face);

  let ring = glint(lamp, p, n, lamp.ring);
  var lampSpec = 0.0;
  if (face > 0.0) { lampSpec = (ring.x + 0.6 * glint(lamp, p, n, INNER).x) * face; }
  // A soft light overhead catches the top edges.
  let topSpec = pow(saturate(dot(n, normalize(vec3f(0.12, -0.75, 0.65)))), 14.0);
  let rim = 1.0 - smoothstep(0.0, 1.6, d);

  // Where refracted light and highlight overlap, roll off instead of clipping to white.
  var lit = through * 0.9 + lampSpec * 1.5;
  lit = lit / (1.0 + 0.6 * lit);
  return SILVER * (0.075 + lit + behind
    + topSpec * 0.42 * face + sheen * (0.08 + 0.3 * (1.0 - facet.x)) + rim * mix(0.16 + 0.25 * ring.y, 0.24 + 0.5 * ring.y, face));
}
