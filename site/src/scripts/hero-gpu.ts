import { init } from 'vgpu';
import type { Gpu } from 'vgpu';

let gpu: Promise<Gpu> | undefined;

// The one GPU device the hero's canvases share, so their clocks agree and the page starts only one.
// Rejects without WebGPU.
export function heroGpu(): Promise<Gpu> {
  return gpu ??= init({ powerPreference: 'low-power' });
}
