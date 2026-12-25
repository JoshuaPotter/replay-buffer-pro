// The hero's dots, in their own pass: one texel per cell of the dot grid, holding what depends only
// on the cell, so the noise runs once per dot. hero-field.wgsl draws them.
import { saturate } from "@vgpu/wgsl-std/math";
import { Params, breath, flareDistance, calm } from "./hero-common.wgsl";
import { Burst, presence } from "./hero-burst.wgsl";
import { CELL, clouds, cellDot, dotRadius, SILVER_DARK, SILVER_LIGHT } from "./halftone.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> rings: array<vec4f, 4>; // spreading from pressed buttons: centre in CSS px, radius, strength
@group(0) @binding(2) var<uniform> bursts: array<Burst, 2>; // dots away on their flight to a saved clip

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

// Light from the presses' rings as they pass. Clouds catch more of it than the gaps between them.
fn ripples(p: vec2f, n: f32) -> f32 {
  var sum = 0.0;
  for (var i = 0; i < 4; i++) {
    let ring = rings[i];
    if (ring.w <= 0.0) { continue; }
    let d = (length(p - ring.xy) - ring.z) / 46.0;
    // Steep at the front, with a tail behind it.
    sum += ring.w * exp(-d * d * select(0.35, 2.5, d > 0.0));
  }
  return sum * (0.3 + 0.7 * n);
}

// A cell's dot: its silver colour, and its radius in cells, or -1 less its radius while it is away.
@fragment fn fs_main(@builtin(position) position: vec4f) -> @location(0) vec4f {
  let t = params.time;
  // Each dot samples the field at its centre.
  let cell = cellDot(floor(position.xy) + vec2f(params.origin));
  // No part of a cell this far out is on the canvas.
  if (any(cell.centre < vec2f(-CELL)) || any(cell.centre > params.size / params.dpr + CELL)) {
    return vec4f(0.0);
  }
  let f = field(cell.centre, t);
  let lum = saturate(f.lum + ripples(cell.centre, f.n)) * calm(params, cell.centre);

  // Small sparse dots read dimmer than their tone, so it peaks bright.
  let tone = mix(0.3, 0.75, lum);
  // A soft diagonal glint that sweeps slowly across the clouds, like light on brushed metal.
  let band = dot(cell.centre, vec2f(0.0035, 0.0018)) - t * 0.12 + f.n * 1.5 + cell.grain * 0.2;
  let sheen = pow(0.5 + 0.5 * sin(band), 8.0) * (0.25 + 0.35 * f.core) * (0.85 + 0.3 * breath(t));
  var radius = dotRadius(cell.grain, lum);
  let index = vec2i(floor(position.xy)) + params.origin;
  let here = min(presence(bursts[0], index, cell.centre), presence(bursts[1], index, cell.centre));
  radius = select(radius * here, -1.0 - radius, here < 0.0);
  return vec4f(tone * mix(SILVER_DARK, SILVER_LIGHT, lum) * (1.0 + sheen), radius);
}
