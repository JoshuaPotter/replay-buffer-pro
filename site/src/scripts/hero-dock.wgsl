// A panel of the hero's plugin demo in the footer's glass: one bevelled sheet, and buttons of the same
// glass on it. The dock, the buffer's strip, the saved clips, the properties window and the message box
// each draw with it. Text, fields and icons are HTML on top of the canvas. The glass is frosted, so the field behind it is only a soft glow, and an
// unseen lamp that follows the mouse lights its edges. Each piece is a quad of its own, so the rest of
// the hero costs nothing extra. All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { Params, frostIn, raysAt } from "./hero-common.wgsl";
import { SILVER, FLAT, Facet, panelLamp, bevelled, panelLight, lampReach } from "./glass.wgsl";
import { boxField } from "./hero-shapes.wgsl";

struct Panel {
  box: vec4f,         // left, top, width, height
  lamp: vec2f,
  radius: f32,        // of its corners
  bevel: f32,
  glow: f32,          // how brightly the lamp at `sweep` lights the sheet, 0..1
  alpha: f32,
  shadow: f32,
  top: f32,           // nothing shows above this, so a clip can come out from under the strip
  sweep: vec2f,       // a second lamp, which passes over a new clip as the pointer would
  // Sized for every save button, KEYS in hero-dock.ts.
  keys: array<vec4f, 13>,   // buttons, from the panel's corner; no width when unused
  states: array<vec4f, 13>, // pressed, hovered and enabled, 0..1
}

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> panel: Panel;
@group(0) @binding(2) var<uniform> rayArea: vec4f; // what lightMap covers: left, top, width, height
@group(0) @binding(3) var lightMap: texture_2d<f32>; // rays off the panels' outlines, from hero-light.wgsl
@group(0) @binding(4) var linear: sampler;
@group(0) @binding(5) var<uniform> origin: vec2f; // where on the hero the canvas starts: not 0 on a panel's own
@group(0) @binding(6) var frost: texture_2d<f32>; // the light behind the glass, from hero-frost.wgsl

const ROOM = 48.0;        // how far past its box a piece can draw; hero-field.ts and PluginDemo.astro have copies
const LAMP_EM = 240.0;    // the footer's letters at full width; hero-field.ts has a copy
// The frosted glass: a milky, nearly opaque face with a fine grain, and the glow behind it.
const MILK = 0.0285;
const GRAIN = 0.017;
const GLOW = 0.295;
const KEY_RADIUS = 10.0;  // PluginDemo.astro has a copy
const KEY_BEVEL = 10.0;
// How much of the lamp's light a button's edge shows, at rest and under the pointer. Many edges light
// up at once, so they are much quieter than the sheet's.
const KEY_REST = 0.2;
const KEY_AWAKE = 0.4;

// The glass's surface `d` px in from an edge whose bevel is `bevel` px wide. It eases into the flat
// face, so the bent light leaves no line where the bevel ends on a wide panel.
fn surface(d: f32, inward: vec2f, bevel: f32) -> Facet {
  let left = 1.0 - saturate(d / bevel);
  if (left <= 0.0) { return FLAT; }
  return bevelled(1.0 - left * left, inward, LAMP_EM);
}

// The fine bright line the lamp draws along an edge near it, `d` px away.
fn outline(lamp: vec2f, p: vec2f, d: f32) -> f32 {
  if (abs(d) > 2.5) { return 0.0; }
  return 1.0 - exp(-0.19 * exp(-d * d * 1.1) * lampReach(panelLamp(lamp, LAMP_EM), p));
}

// What the frosted glass shows: its own face, and the glow behind it, bent by the bevel.
fn through(p: vec2f, facet: Facet, noise: f32) -> f32 {
  return MILK + (noise - 0.5) * GRAIN + frostIn(frost, linear, params, p + facet.bend) * GLOW;
}

// The sheet, `d` px outside its edge, and its soft shadow, which keeps the dots clear of it.
fn sheet(p: vec2f, d: f32, away: vec2f, grain: f32, noise: f32) -> vec4f {
  let edge = 0.6 / params.dpr;
  let shadow = panel.shadow * exp(-max(d, 0.0) / 14.0) * (1.0 - smoothstep(ROOM - 20.0, ROOM, d));
  let cover = 1.0 - smoothstep(-edge, edge, d);
  // The field draws the rays off the outline, so past the edge this only makes up for the shadow. They
  // shine on over the glass, but fainter.
  let rays = raysAt(lightMap, linear, rayArea, p) * mix(1.0, 0.45, cover);
  let light = SILVER * (1.0 - exp(-rays) + outline(panel.lamp, p, d));
  if (cover <= 0.0) { return vec4f(light * shadow, shadow); }
  let facet = surface(-d, -away, panel.bevel);
  let behind = through(p, facet, noise);
  var glass = panelLight(panelLamp(panel.lamp, LAMP_EM), p, -d, facet, behind);
  if (panel.glow > 0.0) {
    let swept = panelLight(panelLamp(panel.sweep, LAMP_EM), p, -d, facet, behind) + SILVER * outline(panel.sweep, p, d);
    glass = max(glass, mix(glass, swept, panel.glow));
  }
  glass += grain;
  return vec4f(glass * cover + light * mix(shadow, 1.0, cover), mix(shadow, 1.0, cover));
}

// A button. Pressed, it swells a little, as its text does, and lights up from under the pointer.
fn button(p: vec2f, i: u32, grain: f32, noise: f32) -> vec4f {
  let state = panel.states[i];
  let key = panel.keys[i];
  let swell = state.x * 1.6;
  let box = vec4f(panel.box.xy + key.xy - swell, key.zw + swell * 2.0);
  let radius = min(KEY_RADIUS + swell, box.w * 0.5);
  let k = boxField(p, box, radius);
  let edge = 0.6 / params.dpr;
  let drop = boxField(p - vec2f(0.0, 2.0), box, radius).x;
  let shadow = 0.25 * state.z * (1.0 - smoothstep(-2.0, 5.0, drop));
  let cover = 1.0 - smoothstep(-edge, edge, k.x);
  if (cover <= 0.0) { return vec4f(0.0, 0.0, 0.0, shadow); }

  let facet = surface(-k.x, -k.yz, KEY_BEVEL);
  let behind = through(p, facet, noise);
  let plain = SILVER * (0.095 + behind + 0.06 * (1.0 - smoothstep(0.0, 1.6, -k.x)));
  let lit = panelLight(panelLamp(panel.lamp, LAMP_EM), p, -k.x, facet, behind + 0.02) + SILVER * outline(panel.lamp, p, k.x);
  let awake = saturate(max(state.x, state.y));
  var body = mix(plain, lit, mix(KEY_REST, KEY_AWAKE, awake)) + SILVER * 0.045 * state.y;
  // The glow starts under the pointer and fills the button.
  let source = clamp(panel.lamp, box.xy, box.xy + box.zw);
  let spread = length(p - source) / (20.0 + 110.0 * max(state.x, 0.0));
  body += SILVER * 0.1 * state.x * exp(-spread * spread);
  // Too long for the buffer: a dull pane that catches no light.
  body = mix(SILVER * (0.08 + behind + 0.035 * (1.0 - smoothstep(0.0, 1.6, -k.x))), body, state.z);
  return vec4f(max(body + grain, vec3f(0.0)) * cover, mix(shadow, 1.0, cover));
}

struct Piece {
  @builtin(position) position: vec4f,
  @location(0) at: vec2f,
  @location(1) @interpolate(flat) piece: u32,
}

// Instance 0 is the sheet, and the rest its buttons.
@vertex fn vs_main(@builtin(vertex_index) vi: u32, @builtin(instance_index) piece: u32) -> Piece {
  var box = panel.box;
  var room = select(ROOM, 2.0, piece == 0u && panel.shadow == 0.0);
  if (piece > 0u) {
    let key = panel.keys[piece - 1u];
    box = vec4f(panel.box.xy + key.xy, key.zw);
    room = select(0.0, 8.0, key.z > 0.0);
  }
  let corner = vec2f(f32(vi & 1u), f32(vi >> 1u));
  var out: Piece;
  out.at = box.xy - room + corner * (box.zw + room * 2.0);
  let clip = (out.at - origin) * params.dpr / params.size * 2.0 - 1.0;
  out.position = vec4f(clip.x, -clip.y, 0.0, 1.0);
  out.piece = piece;
  return out;
}

// Premultiplied colour.
@fragment fn fs_main(in: Piece) -> @location(0) vec4f {
  let p = in.at;
  if (p.y < panel.top) { discard; }
  // A little grain keeps the soft light from banding.
  let noise = unitFloat(pcg2d(vec2u(in.position.xy)).x);
  let grain = (noise - 0.5) / 255.0;
  if (in.piece > 0u) { return button(p, in.piece - 1u, grain, noise) * params.reveal; }
  let edge = boxField(p, panel.box, panel.radius);
  return sheet(p, edge.x, edge.yz, grain, noise) * panel.alpha * params.reveal;
}
