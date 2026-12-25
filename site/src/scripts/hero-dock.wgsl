// The hero's dock in the footer's glass: one bevelled sheet, and save buttons of the same glass on it. The sheet stretches into the properties
// window when that opens. Text, fields and icons are HTML on top of the canvas. An unseen lamp follows
// the mouse and lights all of it. Each piece is a quad of its own over the finished field, so the rest
// of the hero costs nothing extra. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { Params, raysAt } from "./hero-common.wgsl";
import { SILVER, FLAT, Lamp, bevelled, glassLight, lampReach } from "./glass.wgsl";
import { SHEET_RADIUS, boxField } from "./hero-shapes.wgsl";

struct Dock {
  sheet: vec4f,       // the glass: left, top, width, height
  box: vec4f,         // the dock, which its buttons are placed from
  chip: vec4f,        // the newest saved clip
  lamp: vec2f,
  shown: f32,         // how visible the sheet is, 0..1
  keysShown: f32,     // and its buttons
  chipGlow: f32,
  // Sized for every save button, KEYS in hero-dock.ts.
  keys: array<vec4f, 13>,   // save buttons, from the dock's corner; no width when unused
  states: array<vec4f, 13>, // pressed, hovered, enabled, and a saving glint's progress 0..1
}

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> dock: Dock;
@group(0) @binding(2) var<uniform> rayArea: vec4f; // what lightMap covers: left, top, width, height
@group(0) @binding(3) var lightMap: texture_2d<f32>; // rays off the dock's outline, from hero-light.wgsl
@group(0) @binding(4) var linear: sampler;

const ROOM = 48.0;         // how far past its box a piece can draw
const LAMP_EM = 170.0;    // hero-field.ts has a copy
const KEY_RADIUS = 10.0;   // PluginDemo.astro has a copy
// As wide for their size as the bevel on the footer's letters.
const SHEET_BEVEL = 12.0;
const KEY_BEVEL = 5.0;
// Buttons at rest are quieter than the sheet, and brighten under the pointer.
const KEY_REST = 0.4;

// The fine bright line the lamp draws along an edge near it, `d` px away.
fn outline(p: vec2f, d: f32) -> f32 {
  if (abs(d) > 2.5) { return 0.0; }
  return 1.0 - exp(-0.375 * exp(-d * d * 1.1) * lampReach(Lamp(dock.lamp, LAMP_EM), p));
}

// The sheet, `d` px outside its edge, and its soft shadow, which keeps the dots clear of it.
fn sheet(p: vec2f, d: f32, away: vec2f, grain: f32) -> vec4f {
  let edge = 0.6 / params.dpr;
  let shadow = 0.6 * exp(-max(d, 0.0) / 14.0) * (1.0 - smoothstep(ROOM - 20.0, ROOM, d));
  let cover = 1.0 - smoothstep(-edge, edge, d);
  // The field draws the rays off the outline, so past the edge this only makes up for the shadow. They
  // shine on over the glass, but fainter.
  let rays = raysAt(lightMap, linear, rayArea, p) * mix(1.0, 0.3, cover);
  let light = SILVER * (1.0 - exp(-rays) + outline(p, d));
  if (cover <= 0.0) { return vec4f(light * shadow, shadow); }
  let lamp = Lamp(dock.lamp, LAMP_EM);
  let x = saturate(-d / SHEET_BEVEL);
  var facet = FLAT;
  if (x < 1.0) { facet = bevelled(x, -away, LAMP_EM); }
  let glass = glassLight(lamp, p, -d, facet, params.time, -0.01, 0.0) + grain;
  return vec4f(glass * cover + light * mix(shadow, 1.0, cover), mix(shadow, 1.0, cover));
}

// A save button. Pressed, it swells a little, as its text does, and lights up from under the pointer.
fn button(p: vec2f, i: u32, grain: f32) -> vec4f {
  let state = dock.states[i];
  let key = dock.keys[i];
  let swell = state.x * 1.6;
  let box = vec4f(dock.box.xy + key.xy - swell, key.zw + swell * 2.0);
  let radius = min(KEY_RADIUS + swell, box.w * 0.5);
  let k = boxField(p, box, radius);
  let edge = 0.6 / params.dpr;
  let drop = boxField(p - vec2f(0.0, 2.0), box, radius).x;
  let shadow = 0.25 * state.z * (1.0 - smoothstep(-2.0, 5.0, drop));
  let cover = 1.0 - smoothstep(-edge, edge, k.x);

  let x = saturate(-k.x / KEY_BEVEL);
  var facet = FLAT;
  if (x < 1.0) { facet = bevelled(x, -k.yz, LAMP_EM); }
  let plain = SILVER * 0.095;
  let lit = glassLight(Lamp(dock.lamp, LAMP_EM), p, -k.x, facet, params.time, 0.02, 0.0) + SILVER * outline(p, k.x);
  let awake = saturate(max(state.x, state.y));
  var body = mix(plain, lit, mix(KEY_REST, 0.8, awake)) + SILVER * 0.045 * state.y;
  // The glow starts under the pointer and fills the button.
  let source = clamp(dock.lamp, box.xy, box.xy + box.zw);
  let spread = length(p - source) / (20.0 + 110.0 * max(state.x, 0.0));
  body += SILVER * 0.1 * state.x * exp(-spread * spread);
  // A glint crosses it while its clip is written.
  if (state.w > 0.0) {
    let s = (p.x - box.x + (p.y - box.y) * 0.5) / (box.z + box.w * 0.5) - state.w * 1.5 + 0.25;
    body += SILVER * 0.14 * exp(-s * s * 60.0) * (1.0 - state.w * 0.5);
  }
  // Too long for the buffer: a dull pane that catches no light.
  body = mix(SILVER * (0.08 + 0.035 * (1.0 - smoothstep(0.0, 1.6, -k.x))), body, state.z);
  return vec4f(max(body + grain, vec3f(0.0)) * cover, mix(shadow, 1.0, cover)) * dock.keysShown * dock.shown;
}

struct Piece {
  @builtin(position) position: vec4f,
  @location(0) at: vec2f,
  @location(1) @interpolate(flat) piece: u32,
}

// Instance 0 is the sheet, 1 the light around the newest clip, and from 2 on the save buttons.
@vertex fn vs_main(@builtin(vertex_index) vi: u32, @builtin(instance_index) piece: u32) -> Piece {
  var box = dock.sheet;
  var room = ROOM;
  if (piece == 1u) { box = dock.chip; }
  if (piece >= 2u) {
    let key = dock.keys[piece - 2u];
    box = vec4f(dock.box.xy + key.xy, key.zw);
    room = select(0.0, 8.0, key.z > 0.0);
  }
  let corner = vec2f(f32(vi & 1u), f32(vi >> 1u));
  var out: Piece;
  out.at = box.xy - room + corner * (box.zw + room * 2.0);
  let clip = out.at * params.dpr / params.size * 2.0 - 1.0;
  out.position = vec4f(clip.x, -clip.y, 0.0, 1.0);
  out.piece = piece;
  return out;
}

// Premultiplied colour. No alpha adds light.
@fragment fn fs_main(in: Piece) -> @location(0) vec4f {
  let p = in.at;
  if (in.piece == 1u) {
    let d = max(boxField(p, dock.chip, 6.0).x, 0.0);
    return vec4f(SILVER * dock.chipGlow * (0.75 * exp(-d * d * 0.5) + 0.2 * exp(-d / 9.0)), 0.0);
  }
  // A little grain keeps the soft light from banding.
  let grain = (unitFloat(pcg2d(vec2u(in.position.xy)).x) - 0.5) / 255.0;
  if (in.piece >= 2u) { return button(p, in.piece - 2u, grain); }
  let edge = boxField(p, dock.sheet, SHEET_RADIUS);
  return sheet(p, edge.x, edge.yz, grain) * dock.shown * params.reveal;
}
