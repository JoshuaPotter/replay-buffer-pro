// The release button's outline and its lamp, shared by its two passes. All lengths are CSS px.
import { Lamp } from "./glass.wgsl";

export struct Params {
  size: vec2f,   // canvas size
  pill: vec4f,   // the button in it: left, top, width, height
  lamp: vec2f,   // lamp centre
  em: f32,       // the lamp's scale
  page: vec2f,   // the canvas's top-left corner on the page
  time: f32,     // seconds
  dpr: f32,
}

// The footer's rings would each bend in the bevel and show whole behind the label, so the button has a
// single spot, like a stage light. All its light is calmer too: half the footer's, and less again along
// the top, which is one long bright edge here.
export fn pillLamp(params: Params) -> Lamp { return Lamp(params.lamp, params.em, true, 0.5, 0.45); }

// Distance to the button's edge, positive inside, and the direction it grows in.
export fn pillField(pill: vec4f, p: vec2f) -> vec3f {
  let radius = pill.w * 0.5;
  // The nearest point of the line the round ends are drawn around.
  let spine = vec2f(clamp(p.x, pill.x + radius, pill.x + pill.z - radius), pill.y + radius);
  let away = p - spine;
  let far = length(away);
  return vec3f(radius - far, -away / max(far, 0.001));
}
