// The hero's clouds behind the release button, in their own small pass, because their noise is most of
// the cost. All lengths are CSS px.
import { clouds } from "./halftone.wgsl";
import { Params, pillField } from "./release-pill-shape.wgsl";

@group(0) @binding(0) var<uniform> params: Params;

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let p = uv * params.size;
  // Only where the glass can show them.
  var cloud = 0.0;
  if (pillField(params.pill, p).x > -4.0) { cloud = clouds(params.page + p, params.time); }
  return vec4f(cloud, 0.0, 0.0, 1.0);
}
