// What the hero's two passes share: the dots pass (hero-dots.wgsl) and the field (hero-field.wgsl).

export struct Params {
  size: vec2f,     // canvas size in physical pixels
  flare: vec2f,    // flare centre in physical pixels
  calm: vec4f,     // box kept quiet behind the hero copy (x0, y0, x1, y1), physical pixels
  time: f32,       // seconds
  dpr: f32,
  calmLevel: f32,  // how much of the field shows inside the calm box, 0..1
  origin: vec2i,   // the grid cell in the first texel of the dots pass
}

const TAU = 6.2831853;
const BREATH = 7.0;   // seconds per pulse

// 0 at rest, 1 at the top of each breath, eased by the cosine.
export fn breath(t: f32) -> f32 {
  return 0.5 - 0.5 * cos(TAU * t / BREATH);
}

// Distance from the sun to a point in CSS px, in flare radii. The radius is scaled to the hero.
export fn flareDistance(params: Params, p: vec2f) -> f32 {
  let size = params.size / params.dpr;
  let radius = clamp(min(size.x, size.y) * 0.9, 300.0, 680.0);
  return length(p - params.flare / params.dpr) / radius;
}

// 1 in the open field, calmLevel well inside the box behind the hero copy.
export fn calm(params: Params, p: vec2f) -> f32 {
  let box = params.calm / params.dpr;
  let outside = max(max(box.x - p.x, p.x - box.z), max(box.y - p.y, p.y - box.w));
  return mix(params.calmLevel, 1.0, smoothstep(-24.0, 140.0, outside));
}
