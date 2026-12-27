// Fades the hero's canvases in together. Each one reports once it has drawn, or can't, and those that
// drew show in the same frame: the field and the release button load on their own and would otherwise
// appear one after the other.
const waiting = new Set(document.querySelectorAll<HTMLCanvasElement>('[data-hero-canvas]'));
const reveals: (() => void)[] = [];

// `reveal` shows what `canvas` drew. Leave it out when the canvas has nothing to show.
export function heroReady(canvas: HTMLCanvasElement, reveal?: () => void): void {
  waiting.delete(canvas);
  if (reveal) reveals.push(reveal);
  if (waiting.size) return;
  requestAnimationFrame(() => reveals.splice(0).forEach((show) => show()));
}
