// The footer's wordmark: letters of bevelled glass over the hero's halftone clouds, which fill the
// canvas and fade in from the top. A lamp of two rings, one inside the other, gives the glass its highlights and the
// light it bends and splits; it also lights the letters' outlines, whose rays come from
// stage-light.wgsl. The lamp itself is never drawn. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { dotAt, dotMask, SILVER_DARK, SILVER_LIGHT } from "./halftone.wgsl";
import { SILVER, FLAT, letterLamp, bevelled, glassLight, lampReach } from "./glass.wgsl";
import { fieldAt, Letters } from "./stage-letters.wgsl";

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

const PARTICLES = 0.9;  // brightness of the dots, next to the hero's
const SCATTER = 0.03;   // how full the gaps between the clouds are

// The clouds behind the letters, 0..1.
fn cloudAt(p: vec2f) -> f32 {
  return textureSampleLevel(cloudMap, linear, p / params.size, 0.0).r;
}

// How far down the letters a point is, 0 at their top and above, 1 at the bottom of the canvas.
fn depth(p: vec2f) -> f32 {
  return saturate((p.y - letters.field.y) / (params.size.y - letters.field.y));
}

// One field of drifting clouds, loose and sparse where it fades in behind the footer's last row, thickening
// toward the bottom until it looks like the hero's open field: the same density, and dots that brighten
// with the cloud around them. Weighted by eye, because the letters cover most of the lower half.
fn particles(p: vec2f) -> vec3f {
  let cell = dotAt(p);
  let rise = smoothstep(0.0, letters.field.y, cell.centre.y);
  let gain = mix(0.12, 0.48, pow(depth(cell.centre), 1.4));
  let lum = rise * (cloudAt(cell.centre) * gain + SCATTER);
  // An unlit dot still leaves a speck, half covered by the antialiasing, which would show as a grid.
  if (lum < cell.grain * 0.9) { return vec3f(0.0); }
  let fade = mix(0.85, 1.0, saturate(cell.centre.y / params.size.y));
  return PARTICLES * fade * mix(SILVER_DARK, SILVER_LIGHT, lum) * mix(0.3, 0.75, lum) * dotMask(cell, lum, params.dpr);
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
  if (abs(d) < 2.5) { line = exp(-d * d * 1.1) * lampReach(letterLamp(params.lamp, letters.em), p); }
  let light = SILVER * (1.0 - exp(-rays - line * 0.375)) + grain / 255.0;
  if (inside <= 0.0) { return vec4f(open + light, 1.0); }

  let bevel = letters.em * 0.05;
  var facet = FLAT;
  if (d < bevel) {
    let grad = textureSampleLevel(slopes, linear, at, 0.0).rg;
    facet = bevelled(saturate(d / bevel), grad, letters.em);
  }
  let behind = cloudAt(p + facet.bend) * depth(p) * 0.19;
  let glass = glassLight(letterLamp(params.lamp, letters.em), p, d, facet, params.time, behind, 1.0);
  return vec4f(mix(open, glass, inside) + light, 1.0);
}
