import { defineMiddleware } from 'astro:middleware';
import { breakCode } from './lib/break-code';

/** Makes inline code wrap cleanly on every page, whether it comes from Markdown, a component or a string. Code panels (<pre>) stay as written. */
export const onRequest = defineMiddleware(async (_context, next) => {
  const response = await next();
  if (!response.headers.get('content-type')?.includes('text/html')) return response;
  const html = (await response.text()).replace(
    /<(pre|script|style)\b.*?<\/\1>|(<code\b[^>]*>)([^<]+)<\/code>/gs,
    (match, _skipped, open, text) => (open ? `${open}${breakCode(text)}</code>` : match),
  );
  return new Response(html, response);
});
