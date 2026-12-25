// The footer's wordmark: letters of bevelled glass over the hero's halftone clouds, which fill the
// canvas and fade out toward the bottom. A lamp of two rings, one inside the other, gives the glass its highlights and the
// light it bends and splits; it also lights the letters' outlines, whose rays come from
// stage-light.wgsl. The lamp itself is never drawn. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { dotAt, dotMask, SILVER_DARK, SILVER_LIGHT } from "./halftone.wgsl";
import { fieldAt, lampReach, Letters } from "./stage-letters.wgsl";

struct Params {
  size: vec2f,  // canvas size
  lamp: vec2f,  // lamp centre
  time: f32,    // seconds
  dpr: f32,
}
@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> letters: Letters;
@group(0) @binding(2) var glyphs: texture_2d<f32>; // distance to the letter edge in em, positive inside
@group(0) @binding(3) var linear: sampler;
@group(0) @binding(4) var cloudMap: texture_2d<f32>; // the clouds over the canvas, from stage-clouds.wgsl
@group(0) @binding(5) var lightMap: texture_2d<f32>; // rays off the letters' outlines, from stage-light.wgsl
@group(0) @binding(6) var slopes: texture_2d<f32>; // the distance's gradient inside the letters

const SILVER = vec3f(0.9, 0.94, 1.0);
const LAMP = 0.55;      // lamp radius in em
const INNER = 0.2;      // radius of its inner ring in em
const LAMP_POWER = 0.315;
const PARTICLES = 1.15; // strength of the clouds at the top edge

fn density(p: vec2f) -> f32 {
  return saturate(textureSampleLevel(cloudMap, linear, p / params.size, 0.0).r * 0.7 + 0.02);
}

// Full strength at the top edge, falling behind the letters to nothing at the bottom.
fn fade(p: vec2f) -> f32 {
  return PARTICLES * pow(saturate(1.0 - p.y / params.size.y), 1.3);
}

fn particles(p: vec2f) -> vec3f {
  let cell = dotAt(p);
  let lum = density(cell.centre);
  return mix(SILVER_DARK, SILVER_LIGHT, lum) * mix(0.3, 0.75, lum) * dotMask(cell, lum, params.dpr) * fade(p);
}

// The lamp as the letters see it: a soft ring and the bloom around it, with a fainter inner ring and a
// glow in the middle, so letters right behind the pointer are lit too.
fn lamp(p: vec2f) -> f32 {
  let r = length(p - params.lamp) / letters.em;
  let d = abs(r - LAMP) / LAMP;
  let i = abs(r - INNER) / LAMP;
  let outer = 0.95 * exp(-d * d * 60.0) + exp(-d * 7.0) * 0.34 + exp(-d * 1.9) * 0.1;
  let inner = 0.6 * exp(-i * i * 60.0) + 0.22 * exp(-r * r * 9.0);
  return LAMP_POWER * (outer + inner);
}

// The highlight one ring leaves on the glass, and how strongly it reaches this point. A ring is a
// long curve, so both come from its nearest point.
fn glint(p: vec2f, n: vec3f, radius: f32) -> vec2f {
  let away = p - params.lamp;
  let nearest = params.lamp + away / max(length(away), 0.001) * radius * letters.em;
  let to = vec3f(nearest - p, letters.em * 0.45);
  let reach = LAMP_POWER / (1.0 + dot(to, to) / (letters.em * letters.em * 1.4));
  return vec2f(pow(saturate(dot(n, normalize(normalize(to) + vec3f(0.0, 0.0, 1.0)))), 48.0) * reach, reach);
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let at = fieldAt(letters, p);
  let d = textureSampleLevel(glyphs, linear, at, 0.0).r * letters.em; // to the letter edge, positive inside
  let edge = 0.6 / params.dpr;
  let inside = smoothstep(-edge, edge, d);
  var open = vec3f(0.0);
  if (inside < 1.0) { open = particles(p); }

  // The lamp draws a fine bright line along the outlines near it, and their rays shine on past them,
  // over the glass too but fainter. A little grain keeps the soft light from banding.
  let grain = unitFloat(pcg2d(vec2u(p * params.dpr)).x) - 0.5;
  let rays = textureSampleLevel(lightMap, linear, uv, 0.0).r * (1.0 + 0.16 * grain) * mix(1.0, 0.45, inside);
  var line = 0.0;
  if (abs(d) < 2.5) { line = exp(-d * d * 1.1) * lampReach(letters, params.lamp, p); }
  let light = SILVER * (1.0 - exp(-rays - line * 0.375)) + grain / 255.0;
  if (inside <= 0.0) { return vec4f(open + light, 1.0); }

  // Rounded bevel: steep at the edge, flat once it is `bevel` px in.
  let bevel = letters.em * 0.05;
  let x = saturate(d / bevel);
  // The flat faces look straight out and bend nothing, so they need the lamp only once.
  var n = vec3f(0.0, 0.0, 1.0);
  var bend = vec2f(0.0);
  var through: vec3f;
  if (d < bevel) {
    let grad = textureSampleLevel(slopes, linear, at, 0.0).rg;
    let slope = (1.0 - x) / sqrt(max(1.0 - (1.0 - x) * (1.0 - x), 0.04));
    n = normalize(vec3f(-grad * slope, 1.0));
    // Refract the light behind, a little more for blue than for red.
    bend = -n.xy * letters.em * 0.3;
    through = vec3f(lamp(p + bend * 0.88), lamp(p + bend), lamp(p + bend * 1.12));
  } else {
    through = vec3f(lamp(p));
  }

  let ring = glint(p, n, LAMP);
  let reach = ring.y;
  let lampSpec = ring.x + 0.6 * glint(p, n, INNER).x;
  // A soft light overhead catches the top edges.
  let topSpec = pow(saturate(dot(n, normalize(vec3f(0.12, -0.75, 0.65)))), 14.0);
  // A slow glint across the faces, like the hero's sheen.
  let sheen = pow(0.5 + 0.5 * sin(dot(p, vec2f(0.0042, 0.0021)) - params.time * 0.35), 24.0);
  let rim = 1.0 - smoothstep(0.0, 1.6, d);

  // Where refracted light and highlight overlap, roll off instead of clipping to white.
  var lit = through * 0.9 + lampSpec * 1.5;
  lit = lit / (1.0 + 0.6 * lit);
  var glass = SILVER * (0.075 + lit + density(p + bend) * fade(p) * 0.225);
  glass += SILVER * (topSpec * 0.42 + sheen * (0.08 + 0.3 * (1.0 - x)) + rim * (0.24 + 0.5 * reach));
  return vec4f(mix(open, glass, inside) + light, 1.0);
}
