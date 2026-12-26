// Where the footer wordmark's letters are.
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
