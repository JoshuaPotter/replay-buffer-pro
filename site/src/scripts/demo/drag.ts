/** Moves something by a handle with pointer events, within bounds taken when the drag starts. */
export interface DragStart {
  x: number;
  y: number;
  minX: number;
  maxX: number;
  minY: number;
  maxY: number;
}

export const clamp = (value: number, min: number, max: number) => Math.max(min, Math.min(Math.max(min, max), value));

export function makeDraggable(
  handle: HTMLElement,
  begin: () => DragStart | null,
  move: (x: number, y: number) => void,
  end: () => void = () => {},
): void {
  handle.addEventListener('pointerdown', (down) => {
    if (down.button !== 0 || (down.target as Element).closest('button')) return;
    const start = begin();
    if (!start) return;
    down.preventDefault();
    handle.setPointerCapture(down.pointerId);

    const stop = new AbortController();
    handle.addEventListener(
      'pointermove',
      (e) => {
        move(
          clamp(start.x + e.clientX - down.clientX, start.minX, start.maxX),
          clamp(start.y + e.clientY - down.clientY, start.minY, start.maxY),
        );
      },
      { signal: stop.signal },
    );
    handle.addEventListener(
      'lostpointercapture',
      () => {
        stop.abort();
        end();
      },
      { signal: stop.signal },
    );
  });
}
