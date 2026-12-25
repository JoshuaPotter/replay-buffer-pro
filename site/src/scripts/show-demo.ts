// Fades the hero's dock in, together with the field behind it. If this comes late, PluginDemo.astro has
// already faded it in, so don't start over.
export function showDemo(demo: HTMLElement) {
  if (getComputedStyle(demo).opacity === '0') demo.classList.add('is-shown');
}
