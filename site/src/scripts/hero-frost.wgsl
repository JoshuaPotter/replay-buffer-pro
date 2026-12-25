// The light of the dots, spread so wide that no shape is left: what shows through the hero's frosted
// glass. A narrower blur keeps the clouds' streaks, which look like smoke.
// One texel covers a few cells of the dots pass (FROST in hero-field.ts), so the blur costs little.
@group(0) @binding(0) var dotMap: texture_2d<f32>; // from hero-dots.wgsl
@group(0) @binding(1) var linear: sampler;

const REACH = 3;    // samples each way
const SPACING = 7.6; // cells between them
const SOFT = 1.6;   // width of the blur, in samples

@fragment fn fs_main(@location(0) uv: vec2f) -> @location(0) vec4f {
  let cell = SPACING / vec2f(textureDimensions(dotMap));
  var light = 0.0;
  var total = 0.0;
  for (var y = -REACH; y <= REACH; y++) {
    for (var x = -REACH; x <= REACH; x++) {
      let at = vec2f(f32(x), f32(y));
      let weight = exp(-dot(at, at) / (2.0 * SOFT * SOFT));
      light += textureSampleLevel(dotMap, linear, uv + at * cell, 0.0).b * weight;
      total += weight;
    }
  }
  return vec4f(light / total, 0.0, 0.0, 1.0);
}
