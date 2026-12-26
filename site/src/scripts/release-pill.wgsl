// The hero's release button, in the glass of the footer's letters: see glass.wgsl. It is drawn over the
// page, so the light just outside its edge comes out transparent. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { domed, edgeLight, glassLight } from "./glass.wgsl";
import { Params, pillField, pillLamp } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var linear: sampler;
@group(0) @binding(2) var cloudMap: texture_2d<f32>; // from release-pill-clouds.wgsl

const LETTER_EM = 200.0;  // the footer's font size on a desktop, to scale its sheen by

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let lamp = pillLamp(params);
  let field = pillField(params.pill, p);
  let d = field.x;
  if (d < -2.5) { return vec4f(0.0); } // past the light along the outline
  let edge = 0.6 / params.dpr;
  let inside = smoothstep(-edge, edge, d);

  let grain = unitFloat(pcg2d(vec2u(p * params.dpr)).x) - 0.5;
  var colour = edgeLight(lamp, p, d, 0.0);
  // Grain only where there is light: on its own it would show as a box around the button.
  colour = max(colour + grain / 255.0 * saturate(colour.g * 64.0), vec3f(0.0));
  if (inside > 0.0) {
    // Curved all the way across: a bevel around a flat face would light the two separately.
    let facet = domed(saturate(d / (params.pill.w * 0.5)), field.yz, params.em);
    let cloud = textureSampleLevel(cloudMap, linear, (p + facet.bend) / params.size, 0.0).r;
    let depth = saturate((p.y - params.pill.y) / params.pill.w);
    let sheenAt = (p - params.pill.xy) * LETTER_EM / params.em;
    colour += inside * glassLight(lamp, p, d, facet, sheenAt, params.time, cloud * depth * 0.19);
  }
  // Premultiplied, and as opaque as it is bright, which on black is the same as adding the light.
  return vec4f(colour, max(inside, max(colour.r, max(colour.g, colour.b))));
}
