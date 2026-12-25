// The glass around the hero's dock and the light on it. The dock's text, fields and icons are HTML on
// top of the canvas; this paints the panel and save buttons under them in OBS's own colours, set in
// a frame of bevelled glass. A lamp that is never drawn follows the mouse and lights all of it.
// Each piece is a quad of its own over the finished field, so the rest of the hero costs nothing extra.
// All lengths are CSS px.
import { saturate } from "@vgpu/wgsl-std/math";
import { pcg2d, unitFloat } from "@vgpu/wgsl-std/hash";
import { Params, dotIn } from "./hero-common.wgsl";
import { FRAME, SILVER, boxField } from "./hero-shapes.wgsl";

struct Dock {
  box: vec4f,         // the panel: left, top, width, height
  window: vec4f,      // the properties window, which is HTML and only gets a frame
  chip: vec4f,        // the newest saved clip
  lamp: vec2f,
  bar: f32,           // height of the title bar
  foot: f32,          // and of the footer toolbar
  shown: f32,         // how visible the panel is, 0..1
  painted: f32,       // how much of the panel is painted here, 0 while the HTML paints itself
  windowShown: f32,
  chipGlow: f32,
  // Sized for every save button, KEYS in hero-dock.ts.
  keys: array<vec4f, 13>,   // save buttons, from the panel's corner; no width when unused
  states: array<vec4f, 13>, // pressed, hovered, enabled, and a saving glint's progress 0..1
}

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl
@group(0) @binding(2) var<uniform> dock: Dock;

const SHADOW = 48.0;       // how far past its box a piece can draw
const LAMP_HEIGHT = 120.0;
// OBS's dark theme, the same colours as PluginDemo.astro.
const PANEL = vec3f(0.169, 0.184, 0.220);
const BAR = vec3f(0.118, 0.133, 0.161);
const KEY = vec3f(0.290, 0.314, 0.376);
const KEY_HOVER = vec3f(0.333, 0.361, 0.431);
const KEY_OFF = vec3f(0.176, 0.192, 0.224);

// How strongly the lamp reaches a point, 0..1.
fn reach(p: vec2f, spread: f32) -> f32 {
  let to = (dock.lamp - p) / spread;
  return 1.0 / (1.0 + dot(to, to));
}

// The frame's surface across its width: `d` px outside the box, rounded at both edges.
fn frameNormal(d: f32, away: vec2f) -> vec3f {
  let across = d / FRAME * 2.0 - 1.0;          // -1 at the box, 1 at the outer edge
  let lean = sign(across) * pow(abs(across), 2.4);
  return normalize(vec3f(away * lean * 1.5, 1.0));
}

// Light on the frame, over what shows through it.
fn frameLight(p: vec2f, d: f32, n: vec3f) -> vec3f {
  let to = normalize(vec3f(dock.lamp - p, LAMP_HEIGHT));
  let near = reach(p, 230.0);
  let spec = pow(saturate(dot(n, normalize(to + vec3f(0.0, 0.0, 1.0)))), 60.0) * near;
  // A soft light overhead catches the top edges, as on the footer's letters.
  let top = pow(saturate(dot(n, normalize(vec3f(0.12, -0.75, 0.65)))), 14.0);
  let sheen = pow(0.5 + 0.5 * sin(dot(p, vec2f(0.0062, 0.0041)) - params.time * 0.35), 24.0);
  let rim = 1.0 - smoothstep(0.0, 1.4, min(d, FRAME - d));
  let lit = spec * 0.85 + near * near * 0.16 + top * 0.3 + sheen * 0.1 + rim * (0.13 + 0.42 * near);
  return SILVER * (0.07 + lit / (1.0 + 0.6 * lit));
}

// The panel under its buttons.
fn face(p: vec2f) -> vec3f {
  let at = p - dock.box.xy;
  let edge = 0.6 / params.dpr;
  let base = select(PANEL, BAR, at.y < dock.bar);
  // The hairlines under the title bar and over the footer.
  let line = min(abs(at.y - dock.bar + 0.5), abs(at.y - dock.box.w + dock.foot - 0.5));
  return base * mix(0.72, 1.0, smoothstep(0.4, 0.4 + edge, line)) * (1.0 + 0.24 * reach(p, 170.0));
}

// A save button and its shadow. Pressed, it sinks: it shrinks a little, as its text does, and loses
// the shadow.
fn button(p: vec2f, i: u32) -> vec4f {
  let state = dock.states[i];
  let key = dock.keys[i];
  let sink = state.x * key.zw * 0.015;
  let box = vec4f(dock.box.xy + key.xy + sink, key.zw - sink * 2.0);
  let k = boxField(p, box, 4.0);
  let edge = 0.6 / params.dpr;
  let drop = boxField(p - vec2f(0.0, 1.5), box, 4.0).x;
  let shadow = 0.34 * state.z * (1.0 - state.x) * (1.0 - smoothstep(-1.0, 3.0, drop));
  let cover = 1.0 - smoothstep(-edge, edge, k.x);

  let glow = reach(p, 170.0);
  var body = mix(KEY_OFF, mix(KEY, KEY_HOVER, state.y), state.z);
  body *= (1.0 + 0.15 * glow * state.z) * (1.0 - 0.14 * state.x);
  // Its bevelled edge is bright on the side facing the lamp and overhead, dark on the other.
  // Pressed in, the two swap.
  let bevel = 1.0 - smoothstep(0.6, 2.2, -k.x);
  let facing = dot(k.yz, normalize(vec3f(dock.lamp - p, 60.0)).xy);
  body += SILVER * bevel * state.z * mix(1.0, -0.6, state.x) * (facing * 0.3 * glow - k.z * 0.045);
  // A glint crosses it while its clip is written.
  if (state.w > 0.0) {
    let x = (p.x - box.x + (p.y - box.y) * 0.5) / (box.z + box.w * 0.5) - state.w * 1.5 + 0.25;
    body += SILVER * 0.28 * exp(-x * x * 60.0) * (1.0 - state.w * 0.5);
  }
  return vec4f(max(body, vec3f(0.0)) * cover, mix(shadow, 1.0, cover)) * dock.painted * dock.shown;
}

// The glass around a box, with a soft shadow that keeps the dots clear of its edge. It bends the dots
// behind it, and hides those it would stretch into streaks where it is steep.
fn frame(p: vec2f, d: f32, away: vec2f) -> vec4f {
  let edge = 0.6 / params.dpr;
  let shadow = 0.55 * exp(-max(d - FRAME, 0.0) / 10.0) * (1.0 - smoothstep(SHADOW - 20.0, SHADOW, d));
  let cover = 1.0 - smoothstep(FRAME - edge, FRAME + edge, d);
  if (cover <= 0.0) { return vec4f(0.0, 0.0, 0.0, shadow); }
  let n = frameNormal(clamp(d, 0.0, FRAME), away);
  let glass = dotIn(dotMap, params.origin, params.dpr, p - n.xy * 16.0) * 0.8 * smoothstep(0.55, 0.95, n.z) + frameLight(p, d, n);
  return vec4f(glass * cover, mix(shadow, 1.0, cover));
}

struct Piece {
  @builtin(position) position: vec4f,
  @location(0) at: vec2f,
  @location(1) @interpolate(flat) piece: u32,
}

// Instance 0 is the dock, 1 the light around the newest clip, 2 the properties window's frame, and
// from 3 on the save buttons.
@vertex fn vs_main(@builtin(vertex_index) vi: u32, @builtin(instance_index) piece: u32) -> Piece {
  var box = dock.box;
  var room = SHADOW;
  if (piece == 1u) { box = dock.chip; }
  if (piece == 2u) { box = dock.window; }
  if (piece >= 3u) {
    let key = dock.keys[piece - 3u];
    box = vec4f(box.xy + key.xy, key.zw);
    room = select(0.0, 5.0, key.z > 0.0);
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
  if (in.piece >= 3u) { return button(p, in.piece - 3u); }
  if (in.piece == 1u) {
    let d = max(boxField(p, dock.chip, 6.0).x, 0.0);
    return vec4f(SILVER * dock.chipGlow * (0.75 * exp(-d * d * 0.5) + 0.2 * exp(-d / 9.0)), 0.0);
  }
  if (in.piece == 2u) {
    let window = boxField(p, dock.window, 8.0);
    return frame(p, window.x, window.yz) * dock.windowShown;
  }
  let panel = boxField(p, dock.box, 8.0);
  let edge = 0.6 / params.dpr;
  let inside = (1.0 - smoothstep(-edge, edge, panel.x)) * dock.painted;
  var out = vec4f(0.0);
  if (inside < 1.0) { out = frame(p, panel.x, panel.yz) * params.reveal; }
  if (inside > 0.0) {
    // A little grain keeps the soft light from banding.
    let grain = (unitFloat(pcg2d(vec2u(in.position.xy)).x) - 0.5) / 255.0;
    out = mix(out, vec4f(face(p) + grain, 1.0), inside);
  }
  return out * dock.shown;
}
