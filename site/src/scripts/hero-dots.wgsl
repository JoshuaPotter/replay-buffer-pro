// The hero's dots, in their own pass: one texel per cell of the dot grid, holding what depends only
// on the cell, so the noise runs once per dot. hero-field.wgsl draws them.
import { saturate } from "@vgpu/wgsl-std/math";
import { Params, breath, flareDistance, calm, fade } from "./hero-common.wgsl";
import { CELL, clouds, cellDot, dotRadius } from "./halftone.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> rings: array<vec4f, 4>; // spreading from the saved part of the buffer's track: its middle in CSS px, radius, strength
@group(0) @binding(2) var<uniform> spans: vec4f; // half the width of the part each ring spreads from

struct Field {
  lum: f32,   // overall brightness, 0..1
  core: f32,  // how close to the sun, 0..1
  n: f32,     // cloud density
}

// The clouds, lit by the sun, at a point given in CSS px.
fn field(p: vec2f, t: f32) -> Field {
  let r = flareDistance(params, p);
  let pulse = 0.9 + 0.2 * breath(t);
  let n = clouds(p, t);

  // Even ambient light across the hero, so the clouds read edge to edge; the sun only adds a
  // gentle lift around the dock.
  let light = 0.42 + (pow(saturate(1.0 - r), 2.0) * 0.5 + exp(-r * r * 12.0) * 0.25) * pulse;

  var out: Field;
  out.lum = n * light + 0.02;
  out.core = exp(-r * r * 3.5);
  out.n = n;
  return out;
}

// Light from the saves' rings as they pass. Clouds catch more of it than the gaps between them.
fn ripples(p: vec2f, n: f32) -> f32 {
  var sum = 0.0;
  for (var i = 0; i < 4; i++) {
    let ring = rings[i];
    if (ring.w <= 0.0) { continue; }
    let away = abs(p - ring.xy) - vec2f(spans[i], 0.0);
    let d = (length(max(away, vec2f(0.0))) - ring.z) / 46.0;
    // Steep at the front, with a tail behind it.
    sum += ring.w * exp(-d * d * select(0.35, 2.5, d > 0.0));
  }
  return sum * (0.3 + 0.7 * n);
}

// A cell's dot: its brightness, how light its silver is, about how much light it gives (which
// hero-frost.wgsl spreads behind the glass), and its radius in cells.
@fragment fn fs_main(@builtin(position) position: vec4f) -> @location(0) vec4f {
  let t = params.time;
  // Each dot samples the field at its centre.
  let cell = cellDot(floor(position.xy) + vec2f(params.origin));
  // No part of a cell this far out is on the canvas.
  if (any(cell.centre < vec2f(-CELL)) || any(cell.centre > params.size / params.dpr + CELL)) {
    return vec4f(0.0);
  }
  // Nor does it show where the field has faded out, unless its light reaches the glass. A cell over from
  // the edge, because the pixels of one spread that far.
  let past = cell.centre - vec2f(0.0, CELL);
  if (fade(params, past * params.dpr / params.size) <= 0.0 && past.y > params.lowest) { return vec4f(0.0); }
  let f = field(cell.centre, t);
  let lum = saturate(f.lum + ripples(cell.centre, f.n)) * calm(params, cell.centre);

  // Small sparse dots read dimmer than their tone, so it peaks bright.
  let tone = mix(0.3, 0.75, lum);
  // A soft diagonal glint that sweeps slowly across the clouds, like light on brushed metal.
  let band = dot(cell.centre, vec2f(0.0035, 0.0018)) - t * 0.12 + f.n * 1.5 + cell.grain * 0.2;
  let sheen = pow(0.5 + 0.5 * sin(band), 8.0) * (0.25 + 0.35 * f.core) * (0.85 + 0.3 * breath(t));
  return vec4f(tone * (1.0 + sheen), lum, tone * lum, dotRadius(cell.grain, lum));
}
