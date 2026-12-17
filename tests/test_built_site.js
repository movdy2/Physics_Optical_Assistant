// Check the generated Pages output at a project subpath; run after a Jekyll build.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(process.argv[2] || 'docs/_site');
const basePath = '/Physics_Optical_Assistant/';
const origin = 'https://example.test';
const slugs = [...fs.readFileSync(path.join(__dirname, '../docs/index.html'), 'utf8')
  .matchAll(/data-guide="([a-z-]+)"/g)].map((match) => match[1]);
const pages = ['index.html', ...['en', 'ar'].flatMap((lang) =>
  ['index', ...slugs].map((slug) => `${lang}/${slug}.html`))];

for (const page of pages) {
  const html = fs.readFileSync(path.join(root, page), 'utf8');
  assert(!html.includes('{{'), `${page}: unrendered Liquid`);
  const url = new URL(basePath + page, origin);
  for (const match of html.matchAll(/(?:href|src)="([^"]+)"/g)) {
    const target = new URL(match[1], url);
    if (target.origin !== origin) continue;
    assert(target.pathname.startsWith(basePath), `${page}: link escapes project subpath: ${match[1]}`);
    let relative = decodeURIComponent(target.pathname.slice(basePath.length));
    if (!relative || relative.endsWith('/')) relative += 'index.html';
    const resolved = path.resolve(root, relative);
    assert(resolved.startsWith(root + path.sep), `${page}: link escapes output directory`);
    assert(fs.existsSync(resolved), `${page}: missing ${match[1]}`);
  }
  if (page.startsWith('ar/')) assert(/<html\s+lang="ar"\s+dir="rtl"/.test(html), `${page}: Arabic direction`);
  if (page !== 'index.html' && !page.endsWith('/index.html')) {
    assert(/math\/tex|\\\[|\$\$/.test(html), `${page}: no math markup`);
  }
}
console.log(`Built Pages contract passed for ${pages.length} pages.`);
