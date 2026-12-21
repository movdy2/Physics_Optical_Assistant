// Static Pages contract checks. This does not replace a Jekyll build or browser review.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const root = path.resolve(__dirname, '..');
const docs = path.join(root, 'docs');
// Git may check out text files with CRLF on Windows; the contract is about content, not line endings.
const normalizeLines = (text) => text.replace(/\r\n/g, '\n');
assert.equal(normalizeLines('---\r\nlayout: guide\r\n'), '---\nlayout: guide\n');
const read = (name) => normalizeLines(fs.readFileSync(path.join(docs, name), 'utf8'));
const index = read('index.html');
const slugs = [...index.matchAll(/data-guide="([a-z-]+)"/g)].map((match) => match[1]);
assert(slugs.length > 0 && new Set(slugs).size === slugs.length, 'guide links must be unique');
for (const slug of slugs) {
  for (const language of ['en', 'ar']) {
    const other = language === 'en' ? 'ar' : 'en';
    const guide = read(`${language}/${slug}.md`);
    assert(guide.startsWith('---\n') && guide.includes('\nlayout: guide\n'));
    assert(guide.includes(`\nlang: ${language}\n`));
    assert(guide.includes(`\nother_url: /${other}/${slug}.html\n`));
    const mathBlockDelimiters = guide.match(/^\$\$\s*$/gm) || [];
    assert(mathBlockDelimiters.length >= 2 && mathBlockDelimiters.length % 2 === 0,
      `${language}/${slug}: balanced display-math blocks`);
    const source = guide.match(/`(src\/core\/[^`]+)`/);
    assert(source && fs.existsSync(path.join(root, source[1])), `${language}/${slug}: source path`);
    assert(read(`${language}/index.md`).includes(`](${slug}.html)`));
  }
}
assert(index.includes("{{ '/site/styles.css' | relative_url }}"));
assert(index.includes("{{ '/site/site.js' | relative_url }}"));
for (const asset of [
  'PHY104OpticalAssistant-5.0.0-Windows-x64-Setup.exe',
  'PHY104OpticalAssistant-5.0.0-Windows-x64-portable.zip',
  'PHY104OpticalAssistant-5.0.0-Linux-x86_64.AppImage',
  'phy104-optical-assistant_5.0.0-1_amd64.deb',
  'SHA256SUMS.txt',
]) {
  assert(index.includes(`https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v5.0.0/${asset}`), `missing v5 download: ${asset}`);
}
assert(read('_layouts/guide.html').includes("{{ page.other_url | relative_url }}"));
// Recalculate representative numerical examples independently of the prose.
const degrees = (radians) => radians * 180 / Math.PI;
const prismDeviation = 2 * degrees(Math.asin(1.5 * Math.sin(Math.PI / 6))) - 60;
assert(Math.abs(prismDeviation - 37.18) < 0.01);
for (const language of ['en', 'ar']) assert(read(`${language}/prism.md`).includes('37.18°'));
// The signed spherical-interface examples include a focal pole and both finite branches.
const sphericalImage = (n1, n2, radius, object) => n2 / ((n2 - n1) / radius - n1 / object);
assert(Math.abs(sphericalImage(1, 1.5, 0.1, 0.3) - 0.9) < 1e-12);
assert(Math.abs(sphericalImage(1, 1.5, 0.1, 0.18) + 2.7) < 1e-12);
assert(Math.abs(sphericalImage(1, 1.5, 0.1, 0.22) - 3.3) < 1e-12);
assert(Math.abs(1 / 1.333 - 0.750) < 0.001);
for (const language of ['en', 'ar']) {
  const guide = read(`${language}/spherical-surface.md`);
  for (const value of ['0.9 m', '−2.7 m', '+3.3 m', '0.750 m']) assert(guide.includes(value));
}
const gratingAngle = degrees(Math.asin(0.5 / 2));
assert(Math.abs(gratingAngle - 14.48) < 0.01);
for (const language of ['en', 'ar']) {
  assert(read(`${language}/grating.md`).includes('14.48°'));
  assert(read(`${language}/grating.md`).includes('\\sin\\theta_m+\\sin\\theta_i'));
}

// Exercise the real switcher using a tiny DOM stand-in at a project-subpath URL.
const base = 'https://example.test/project/';
let callback;
const cards = slugs.map((slug) => ({ dataset: {guide: slug}, href: '' }));
const labels = [{tagName: 'P', dataset: {en: 'Experiments', ar: 'التجارب'}, textContent: ''}];
const navigation = {label: '', setAttribute(_key, value) { this.label = value; }};
const indexLink = {href: 'en/index.html'};
const button = {addEventListener(_event, handler) { callback = handler; }, setAttribute(_key, value) { this.label = value; }};
const document = {
  documentElement: {lang: 'en', dir: 'ltr'},
  getElementById: () => button,
  querySelectorAll: (query) => query === '[data-en][data-ar]' ? labels : cards,
  querySelector: (query) => query === 'nav' ? navigation : indexLink,
};
vm.runInNewContext(read('site/site.js'), {document});
callback();
assert.equal(document.documentElement.lang, 'ar');
assert.equal(document.documentElement.dir, 'rtl');
assert.equal(new URL(cards[0].href, base).href, `${base}ar/${slugs[0]}.html`);
assert.equal(new URL(indexLink.href, base).href, `${base}ar/index.html`);
assert.equal(labels[0].textContent, 'التجارب');
callback();
assert.equal(document.documentElement.lang, 'en');
assert.equal(document.documentElement.dir, 'ltr');
assert.equal(new URL(cards[0].href, base).href, `${base}en/${slugs[0]}.html`);
assert.equal(new URL(indexLink.href, base).href, `${base}en/index.html`);
console.log(`Site contract passed for ${slugs.length} bilingual guides.`);
