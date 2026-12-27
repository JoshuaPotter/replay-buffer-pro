// The hero's release button: a panel of the site's glass (glass.wgsl), frosted, with an unseen lamp that
// lights its bevel and throws rays off its outline. It is drawn over the page, so the light past its edge
// comes out transparent. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { edgeLight, panelLamp, panelLight, softBevelled } from "./glass.wgsl";
import { Params, pillField } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var linear: sampler;
@group(0) @binding(2) var cloudMap: texture_2d<f32>; // the light behind the glass, from release-pill-clouds.wgsl
@group(0) @binding(3) var lightMap: texture_2d<f32>; // rays off the outline, from release-pill-light.wgsl

const BEVEL = 0.175; // width of the bevel in em
// The frosted glass: a milky, nearly opaque face with a fine grain, and the glow behind it.
const MILK = 0.0285;
const GRAIN = 0.017;
const GLOW = 0.295;
const SHADOW = 0.6;  // of the soft shadow that keeps the hero's dots clear of the edge

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let lamp = panelLamp(params.lamp, params.em);
  let field = pillField(params.pill, p);
  let d = field.x;
  var rays = textureSampleLevel(lightMap, linear, uv, 0.0).r;
  if (d < -params.em * 0.2 && rays < 0.001) { return vec4f(0.0); } // most of the canvas
  let edge = 0.6 / params.dpr;
  let inside = smoothstep(-edge, edge, d);
  let noise = unitFloat(pcg2d(vec2u(p * params.dpr)).x) - 0.5;

  rays *= mix(1.0, 0.45, inside); // they shine on over the glass, but fainter
  var colour = edgeLight(lamp, p, d, rays, 0.19);
  // Grain keeps the soft light from banding, but only where there is light: on its own it would show as
  // a box around the button.
  colour = max(colour + noise / 255.0 * saturate(colour.g * 64.0), vec3f(0.0));
  if (inside > 0.0) {
    let facet = softBevelled(d / (BEVEL * params.em), field.yz, params.em);
    let glow = textureSampleLevel(cloudMap, linear, (p + facet.bend) / params.size, 0.0).r;
    let behind = MILK + noise * GRAIN + glow * GLOW + 0.045 * params.hover;
    colour += inside * panelLight(lamp, p, d, facet, behind);
  }
  // Premultiplied, and at least as opaque as it is bright, which on black is the same as adding the light.
  let shadow = SHADOW * exp(-max(-d, 0.0) / (params.em * 0.06)) * smoothstep(-params.em * 0.2, 0.0, d);
  return vec4f(colour, max(mix(shadow, 1.0, inside), max(colour.r, max(colour.g, colour.b))));
}
