export const SHEET_RADIUS = 24.0; // corners of the dock's glass; PluginDemo.astro has a copy

// Distance to a rounded box, negative inside, and the direction away from it, for the dock
// (hero-dock.wgsl) and the particles passing behind it (hero-burst.wgsl).
export fn boxField(p: vec2f, box: vec4f, radius: f32) -> vec3f {
  let q = p - box.xy - box.zw * 0.5;
  let a = abs(q) - box.zw * 0.5 + radius;
  let d = length(max(a, vec2f(0.0))) + min(max(a.x, a.y), 0.0) - radius;
  var g = select(vec2f(0.0, 1.0), vec2f(1.0, 0.0), a.x > a.y);
  if (a.x > 0.0 && a.y > 0.0) { g = normalize(a); }
  return vec3f(d, g * select(vec2f(-1.0), vec2f(1.0), q >= vec2f(0.0)));
}
