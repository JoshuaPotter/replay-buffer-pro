// The footer's wordmark: letters of bevelled glass over the hero's halftone clouds, which fill the
// canvas and fade out toward the bottom. A ring-shaped lamp gives the glass its highlights and the
// light it bends and splits; the lamp itself is never drawn. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { dotAt, dotMask, SILVER_DARK, SILVER_LIGHT } from "./halftone.wgsl";

struct Params {
  size: vec2f,  // canvas size
  lamp: vec2f,  // lamp centre
  em: f32,      // wordmark font size
  time: f32,    // seconds
  dpr: f32,
  field: vec4f, // the letter field's top-left and size in the canvas
  shift: vec2f, // the last line's offset from where the field has it, in em
  split: f32,   // the field's cut above its last line, in em from its top
}
@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var glyphs: texture_2d<f32>; // distance to the letter edge in em, positive inside
@group(0) @binding(2) var linear: sampler;
@group(0) @binding(3) var cloudMap: texture_2d<f32>; // the clouds over the canvas, from stage-clouds.wgsl

const SILVER = vec3f(0.9, 0.94, 1.0);
const LAMP = 0.55;      // lamp radius in em
const LAMP_POWER = 0.42;
const PARTICLES = 1.15; // strength of the clouds at the top edge

// The field has the lines stacked, so the last one is looked up wherever the page has put it. The
// cuts fall between letters, where only the distance's sign matters.
fn letters(p: vec2f) -> f32 {
  var q = (p - params.field.xy) / params.em;
  let moved = q - params.shift;
  if (moved.y > params.split && moved.x > 0.0) {
    q = moved;
  } else if (q.y > params.split) {
    return -params.em; // outside: the last line isn't where it was baked
  }
  return textureSampleLevel(glyphs, linear, q * params.em / params.field.zw, 0.0).r * params.em;
}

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

// The lamp as the letters see it: a soft ring and the bloom around it.
fn lamp(p: vec2f) -> f32 {
  let radius = LAMP * params.em;
  let d = abs(length(p - params.lamp) - radius) / radius;
  return LAMP_POWER * (0.95 * exp(-d * d * 60.0) + exp(-d * 7.0) * 0.34 + exp(-d * 1.9) * 0.1);
}

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let d = letters(p);
  let edge = 0.6 / params.dpr;
  let inside = smoothstep(-edge, edge, d);
  var open = vec3f(0.0);
  if (inside < 1.0) { open = particles(p); }
  if (inside <= 0.0) { return vec4f(open, 1.0); }

  // Rounded bevel: steep at the edge, flat once it is `bevel` px in.
  let bevel = params.em * 0.05;
  let x = saturate(d / bevel);
  // The flat faces look straight out and bend nothing, so they need the lamp only once.
  var n = vec3f(0.0, 0.0, 1.0);
  var bend = vec2f(0.0);
  var through: vec3f;
  if (d < bevel) {
    let e = 1.25;
    let grad = vec2f(letters(p + vec2f(e, 0.0)) - letters(p - vec2f(e, 0.0)), letters(p + vec2f(0.0, e)) - letters(p - vec2f(0.0, e))) / (2.0 * e);
    let slope = (1.0 - x) / sqrt(max(1.0 - (1.0 - x) * (1.0 - x), 0.04));
    n = normalize(vec3f(-grad * slope, 1.0));
    // Refract the light behind, a little more for blue than for red.
    bend = -n.xy * params.em * 0.3;
    through = vec3f(lamp(p + bend * 0.88), lamp(p + bend), lamp(p + bend * 1.12));
  } else {
    through = vec3f(lamp(p));
  }

  // The lamp is a long curve, so highlights come from its nearest point.
  let away = p - params.lamp;
  let nearest = params.lamp + away / max(length(away), 0.001) * LAMP * params.em;
  let to = vec3f(nearest - p, params.em * 0.45);
  let reach = LAMP_POWER / (1.0 + dot(to, to) / (params.em * params.em * 1.4));
  let lampSpec = pow(saturate(dot(n, normalize(normalize(to) + vec3f(0.0, 0.0, 1.0)))), 48.0) * reach;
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
  return vec4f(mix(open, glass, inside), 1.0);
}
