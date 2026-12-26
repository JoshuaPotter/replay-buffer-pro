// The hero's release button, in the glass of the footer's letters: see glass.wgsl. It is drawn over the
// page, so the light around it comes out transparent. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { bevelled, edgeLight, FLAT, glassLight } from "./glass.wgsl";
import { Params, pillField, pillLamp } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var linear: sampler;
@group(0) @binding(2) var lightMap: texture_2d<f32>; // rays and clouds, from release-pill-light.wgsl

const BEVEL = 7.0;        // px; the label starts where it ends
const LETTER_EM = 200.0;  // the footer's font size on a desktop, to scale its sheen by

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let lamp = pillLamp(params);
  let field = pillField(params.pill, p);
  let d = field.x;
  let edge = 0.6 / params.dpr;
  let inside = smoothstep(-edge, edge, d);

  // Most of the canvas is past the outline, where at most a faint ray falls.
  let ray = textureSampleLevel(lightMap, linear, uv, 0.0).r;
  if (d < -2.5 && ray < 0.001) { return vec4f(0.0); }

  let grain = unitFloat(pcg2d(vec2u(p * params.dpr)).x) - 0.5;
  let rays = ray * (1.0 + 0.16 * grain) * mix(1.0, 0.45, inside);
  var colour = edgeLight(lamp, p, d, rays);
  // Grain only where there is light: on its own it would show as a box around the button.
  colour = max(colour + grain / 255.0 * saturate(colour.g * 64.0), vec3f(0.0));
  if (inside > 0.0) {
    var facet = FLAT;
    if (d < BEVEL) { facet = bevelled(saturate(d / BEVEL), field.yz, params.em); }
    let cloud = textureSampleLevel(lightMap, linear, (p + facet.bend) / params.size, 0.0).g;
    let depth = saturate((p.y - params.pill.y) / params.pill.w);
    let sheenAt = (p - params.pill.xy) * LETTER_EM / params.em;
    colour += inside * glassLight(lamp, p, d, facet, sheenAt, params.time, cloud * depth * 0.19);
  }
  // Premultiplied, and as opaque as it is bright, which on black is the same as adding the light.
  return vec4f(colour, max(inside, max(colour.r, max(colour.g, colour.b))));
}
