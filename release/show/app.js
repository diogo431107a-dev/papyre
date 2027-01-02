import { readFile } from 'node:fs/promises';

const LINK = /https?:\/\/[^\s"'`]+/gi;   // a regex, not a comment
const half = total / 2 / count;

/** Turns pages into a list. */
export async function render(pages, { limit = 1_000 } = {}) {
  const items = pages.map(p => `
    <li class="${p.open ? 'open' : "closed"}">
      ${p.links.map(l => `<a href="${l}">${l}</a>`).join('')}
      // still text
    </li>`);
  return `<ul>${items.slice(0, limit).join('\n')}</ul>`;
}

class Editor extends EventTarget {
  #text = '';
  get words() { return this.#text.match(/\S+/g)?.length ?? 0; }

  async open(path) {
    this.#text = await readFile(path, 'utf8');
    if (LINK.test(this.#text)) return null;
    for (const line of this.#text.split('\n')) console.log(line);
    return true;
  }
}
