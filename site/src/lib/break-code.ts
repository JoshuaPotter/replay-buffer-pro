/** The longest piece of code kept on one line. Longer ones, such as release file names, may break at their hyphens, and app IDs after a dot. */
const MAX_PIECE = 28;
const span = (html: string) => `<span class="nowrap">${html}</span>`;

/**
 * Marks where inline code may wrap: at spaces and after the slashes in a path, not at the hyphens inside a name.
 * Takes and returns escaped HTML. `end` is markup that stays on the line with the last piece.
 */
export function breakCode(text: string, end = ''): string {
  const pieces = text.match(/\s+|(?:(?:[A-Z]:|~|\.)?[\\/]+)?[^\\/\s]+[\\/]*|[\\/]+/g) ?? [];
  return pieces
    .map((piece, i) => {
      if (/^\s/.test(piece)) return piece;
      const tail = i === pieces.length - 1 ? end : '';
      const wrap = /[\\/]$/.test(piece) && !tail ? '<wbr>' : '';
      if (piece.replace(/&[^;]+;/g, '_').length <= MAX_PIECE) return span(piece + tail) + wrap;
      return piece.replace(/\.(?=[A-Z])/g, '.<wbr>').replace(/[^->]+$/, (last) => span(last + tail)) + wrap;
    })
    .join('');
}
