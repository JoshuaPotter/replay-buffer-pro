import { defineHastPlugin } from 'satteri';
import type { Element, ElementContent } from 'hast';

/** Absolute site URLs in Markdown become relative links, so the source reads well as a standalone .md file. */
const SITE = 'https://joshuapotter.github.io/replay-buffer-pro/';

const isElement = (node: unknown, tag?: string): node is Element =>
  (node as Element)?.type === 'element' && (!tag || (node as Element).tagName === tag);

/** GitHub's alert syntax (`> [!NOTE]`), so the Markdown twins read well too. */
const CALLOUT = /^\[!(NOTE|TIP|WARNING)\]\s*/;

/**
 * Renders Markdown with the site's components and link rules: tables become .table-wrap > table.compare
 * with row headers, fenced code becomes a .surface code panel (labelled by the fence's title="…"), site links
 * become relative (every Markdown page sits one level below the root) and other links open in a new tab.
 * Alerts become callouts, the bold phrase that opens a bullet is marked as its lead-in, and h2 and h3 headings with a written `{#id}` link to themselves.
 */
export const prosePlugin = defineHastPlugin({
  name: 'replay-buffer-pro-prose',
  element: [
    {
      filter: ['a'],
      visit(node, ctx) {
        const href = String(node.properties.href ?? '');
        if (href.startsWith(SITE)) {
          ctx.setProperty(node, 'href', `../${href.slice(SITE.length)}`);
        } else if (/^https?:\/\//.test(href)) {
          ctx.setProperty(node, 'rel', 'noopener');
          ctx.setProperty(node, 'target', '_blank');
        }
      },
    },
    {
      filter: ['h2', 'h3'],
      visit(node, ctx) {
        const id = node.properties.id;
        if (typeof id !== 'string' || node.children.some((child) => isElement(child, 'a'))) return;
        const link: Element = { type: 'element', tagName: 'a', properties: { href: `#${id}`, className: ['heading-link'] }, children: node.children };
        ctx.replaceNode(node, { ...node, children: [link] });
      },
    },
    {
      // The bold phrase that opens a bullet names it, unlike bold text further in or in a numbered step.
      filter: ['li'],
      visit(node, ctx) {
        const first = node.children.find((child) => child.type !== 'text' || child.value.trim());
        if (!isElement(first, 'strong') || !isElement(ctx.parent(node), 'ul')) return;
        ctx.setProperty(first, 'className', ['lead-in']);
      },
    },
    {
      filter: ['blockquote'],
      visit(node, ctx) {
        const [first, ...rest] = node.children.filter((child) => isElement(child));
        const text = first?.children[0];
        const kind = text?.type === 'text' ? CALLOUT.exec(text.value)?.[1] : undefined;
        if (!kind || text?.type !== 'text') return;
        const label: Element = { type: 'element', tagName: 'strong', properties: { className: ['callout-label'] }, children: [{ type: 'text', value: kind[0] + kind.slice(1).toLowerCase() }] };
        const body: Element = { ...first, children: [{ type: 'text', value: text.value.replace(CALLOUT, '') }, ...first.children.slice(1)] };
        ctx.replaceNode(node, {
          type: 'element',
          tagName: 'div',
          properties: { className: ['callout', `callout-${kind.toLowerCase()}`], role: 'note' },
          children: [label, body, ...rest],
        });
      },
    },
    {
      filter: ['table'],
      visit(node, ctx) {
        ctx.setProperty(node, 'className', ['compare']);
        ctx.wrapNode(node, { raw: '<div class="table-wrap"></div>' });
      },
    },
    {
      filter: ['th'],
      visit(node, ctx) {
        ctx.setProperty(node, 'scope', 'col');
      },
    },
    {
      // The first cell of each body row labels the row.
      filter: ['td'],
      visit(node, ctx) {
        const row = ctx.parent(node);
        const index = ctx.indexOf(node) ?? 0;
        if (row.children.slice(0, index).some((child) => isElement(child))) return;
        ctx.replaceNode(node, { type: 'element', tagName: 'th', properties: { scope: 'row' }, children: node.children });
      },
    },
    {
      filter: ['pre'],
      visit(node, ctx) {
        const code = node.children.find((child) => isElement(child, 'code'));
        // Sätteri keeps the fence's info string after the language in data.meta.
        const meta = (code?.data as { meta?: string } | undefined)?.meta ?? '';
        const label = /title="([^"]+)"/.exec(meta)?.[1];
        const pre: Element = { ...node, properties: { className: ['log'] } };
        const children: ElementContent[] = [];
        if (label) {
          children.push({
            type: 'element',
            tagName: 'div',
            properties: { className: ['surface-bar'] },
            children: [{ type: 'element', tagName: 'span', properties: { className: ['surface-label', 'mono'] }, children: [{ type: 'text', value: label }] }],
          });
        }
        children.push({ type: 'element', tagName: 'div', properties: { className: ['surface-body'] }, children: [pre] });
        ctx.replaceNode(node, { type: 'element', tagName: 'div', properties: { className: ['surface'] }, children });
      },
    },
  ],
});
