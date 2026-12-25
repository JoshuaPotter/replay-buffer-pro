// The light that shines past the footer's letters, in its own small pass: it's soft, so one texel per
// few CSS px is plenty. The lamp lights the letters' outlines, and each outline throws rays away from
// it. Nothing is drawn between the lamp and the letters, so the lamp stays out of sight. After vgpu's
// Next.js Flare example, with the letters' distance field in place of its rim and blur passes.
// All lengths are CSS px.
import { letterLamp, lampReach } from "./glass.wgsl";
import { edgeDistance, Letters } from "./stage-letters.wgsl";

struct Params {
  size: vec2f, // canvas size
  lamp: vec2f, // lamp centre
}
@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var<uniform> letters: Letters;
@group(0) @binding(2) var glyphs: texture_2d<f32>; // distance to the letter edge in em, positive inside
@group(0) @binding(3) var linear: sampler;

const STEPS = 24;
const LENGTH = 2.0;  // longest ray in em
const OUTLINE = 0.017; // half width of a lit outline in em

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  let em = letters.em;
  let to = params.lamp - p;
  let far = length(to) / em;
  if (far > 4.0) { return vec4f(0.0); } // too far from the lamp for its rays to show
  let ray = to / max(far, 0.001) * min(far, LENGTH);

  // Walk toward the lamp and add up the lit outlines on the way. The steps grow with the distance,
  // and the outlines widen and dim to match, so none falls between two steps and shows as a band.
  var rays = 0.0;
  for (var i = 0; i < STEPS; i++) {
    let s = (f32(i) + 0.5) / f32(STEPS);
    let q = p + ray * s * s;
    let stride = min(far, LENGTH) * 2.0 * s / f32(STEPS);
    let width = OUTLINE + stride * 0.52;
    let d = edgeDistance(glyphs, linear, letters, q) / em / width;
    rays += exp(-d * d) * OUTLINE / width * stride * exp(-s * s * min(far, LENGTH) * 2.2) * lampReach(letterLamp(params.lamp, em), q);
  }

  // Raising the contrast thins the haze between the beams; a higher power clears it.
  rays = pow(rays * 3.25, 1.35);

  // Fade in below the top edge, where the canvas meets the flat footer.
  return vec4f(rays * 0.5 * smoothstep(0.0, em * 0.35, p.y), 0.0, 0.0, 1.0);
}
