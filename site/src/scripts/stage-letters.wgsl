// Where the footer wordmark's letters are and how the lamp lights them, shared by the glass and by the
// light that shines past it.
export struct Letters {
  field: vec4f, // the letter field's top-left and size in the canvas, CSS px
  shift: vec2f, // the last line's offset from where the field has it, in em
  split: f32,   // the field's cut above its last line, in em from its top
  em: f32,      // wordmark font size in CSS px
}

// Where in the letter field (0..1) to look up a point in CSS px. The field has the lines stacked, so
// the last one is looked up wherever the page has put it. The cuts fall between letters, where only
// the distance's sign matters.
export fn fieldAt(l: Letters, p: vec2f) -> vec2f {
  var q = (p - l.field.xy) / l.em;
  let moved = q - l.shift;
  if (moved.y > l.split && moved.x > 0.0) {
    q = moved;
  } else if (q.y > l.split) {
    return vec2f(0.0); // the empty corner: the last line isn't where it was baked
  }
  return q * l.em / l.field.zw;
}

// The same distance, but good away from the letters too: it keeps growing outside the field and has no
// seam where the last line was cut off. Takes two lookups.
export fn edgeDistance(glyphs: texture_2d<f32>, linear: sampler, l: Letters, p: vec2f) -> f32 {
  let size = l.field.zw / l.em;
  let q = (p - l.field.xy) / l.em;
  let first = clamp(q, vec2f(0.0), vec2f(size.x, l.split));
  let last = clamp(q - l.shift, vec2f(0.0, l.split), size);
  return max(
    textureSampleLevel(glyphs, linear, first / size, 0.0).r - distance(q, first),
    textureSampleLevel(glyphs, linear, last / size, 0.0).r - distance(q - l.shift, last)) * l.em;
}

// How brightly the lamp lights an outline at `p`.
export fn lampReach(l: Letters, lamp: vec2f, p: vec2f) -> f32 {
  let away = (p - lamp) / l.em;
  let fall = 1.0 + dot(away, away) * 0.9;
  return 1.0 / (fall * fall);
}
