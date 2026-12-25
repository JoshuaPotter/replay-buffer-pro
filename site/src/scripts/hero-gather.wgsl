// Picks the dots a saved clip draws out of the wave: runs once per save, over the cells of the grid
// around the dock, and lists the ones that are lit and leaving, so hero-sparks.wgsl draws only those.
import { cellDot } from "./halftone.wgsl";
import { Burst, Mote, cellRandom, leaves } from "./hero-burst.wgsl";

@group(0) @binding(0) var<uniform> burst: Burst;
@group(0) @binding(1) var<uniform> origin: vec2i; // the grid cell in the first texel of the dots pass
@group(0) @binding(2) var<uniform> cells: vec4i;  // the first cell to look at, and how many each way
@group(0) @binding(3) var dotMap: texture_2d<f32>; // each cell's dot, from hero-dots.wgsl
@group(0) @binding(4) var<storage, read_write> motes: array<Mote>;
@group(0) @binding(5) var<storage, read_write> call: array<atomic<u32>, 4>; // the draw's arguments; the second is how many

@compute @workgroup_size(8, 8) fn cs_main(@builtin(global_invocation_id) id: vec3u) {
  let at = vec2i(id.xy);
  let cell = cells.xy + at;
  let texel = cell - origin;
  if (any(at >= cells.zw) || any(texel < vec2i(0)) || any(texel >= vec2i(textureDimensions(dotMap)))) { return; }
  let lit = textureLoad(dotMap, texel, 0);
  if (lit.a < 0.02) { return; }
  let start = cellDot(vec2f(cell)).centre;
  let left = leaves(burst, cell, start);
  if (left < 0.0) { return; }
  let slot = atomicAdd(&call[1], 1u);
  if (slot >= arrayLength(&motes)) { return; }
  motes[slot] = Mote(start, cellRandom(cell, burst.seed + 1.0), left, lit.a, lit.g, 0.0);
}
