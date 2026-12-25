// The light of the dots, spread so wide that no shape is left: what shows through the hero's frosted
// glass. A narrower blur keeps the clouds' streaks, which look like smoke.
// One texel covers a few cells of the dots pass (FROST in hero-field.ts), so the blur costs little.
import { rotate2d } from "@vgpu/wgsl-std/math";
import { CELL, ANGLE } from "./halftone.wgsl";

struct Glass {
  near: vec4f,   // the box that holds every panel, and room for its bevel to bend the light (x0, y0, x1, y1), CSS px
  origin: vec2i, // as in Params in hero-common.wgsl
  cells: vec2f,
}

@group(0) @binding(0) var dotMap: texture_2d<f32>; // from hero-dots.wgsl
@group(0) @binding(1) var linear: sampler;
@group(0) @binding(2) var<uniform> glass: Glass;

const REACH = 3;    // samples each way
const SPACING = 7.6; // cells between them
// How much each sample counts, by how far out it is: exp(-i * i / (2 * 1.6 * 1.6)), as shares of the whole row.
const WEIGHTS = array(0.256038, 0.210611, 0.117223, 0.044147);

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = rotate2d((vec2f(glass.origin) + uv * glass.cells) * CELL, -ANGLE);
  if (any(p < glass.near.xy) || any(p > glass.near.zw)) { return vec4f(0.0); } // no glass here
  let cell = SPACING / glass.cells;
  var light = 0.0;
  for (var y = -REACH; y <= REACH; y++) {
    for (var x = -REACH; x <= REACH; x++) {
      let at = vec2f(f32(x), f32(y));
      light += textureSampleLevel(dotMap, linear, uv + at * cell, 0.0).b * WEIGHTS[abs(x)] * WEIGHTS[abs(y)];
    }
  }
  return vec4f(light, 0.0, 0.0, 1.0);
}
