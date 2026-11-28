import { readFile, access } from 'node:fs/promises';
import { pathToFileURL, fileURLToPath } from 'node:url';
import { createDocumentation, createLink, parseLink, hasAnchor } from '../external/CyDoc/dist/index.js';
import assert from 'node:assert/strict';

const root = new URL('../', import.meta.url);
const read = async path => readFile(new URL(path, root), 'utf8');
const manifest = JSON.parse(await read('Documentation/DocData/manifest.json'));
const config = JSON.parse(await read('.CyDocBuild/cydoc.config.json'));
const legacy = JSON.parse(await read('.CyDocBuild/contracts/legacy-routes.json'));
const report = JSON.parse(await read('Documentation/DocData/translation-report.json'));
const docs = createDocumentation(manifest);
assert.equal(manifest.defaultLocale, 'en');
assert.deepEqual(docs.availableLocales().map(locale => locale.code).sort(), ['en', 'fr']);
for (const key of ['missing', 'outdated', 'untracked']) assert.deepEqual(report[key], []);
const en = docs.pages('en');
assert.equal(manifest.pages.length, en.length * 2);
assert.equal(report.current, en.length);
for (const original of en) {
  const translated = docs.resolve(original.id, 'fr').page;
  assert.equal(translated.locale, 'fr');
  assert.equal(translated.sourceRevision, original.revision);
  for (const key of ['parent', 'previous', 'next', 'kind'])
    assert.equal(translated[key], original[key], `${original.id}: ${key} differs across locales`);
  assert.deepEqual(translated.headings.map(h => h.id), original.headings.map(h => h.id));
  assert.notEqual(translated.text, original.text, `${original.id}: copied translation`);
}
const validateRoute = hash => {
  const route = parseLink(hash);
  const resolved = docs.resolve(route.pageId, route.locale);
  assert.ok(resolved && resolved.page.locale === route.locale, `Missing route ${hash}`);
  if (route.anchor) assert.ok(hasAnchor(resolved.page, route.anchor), `Missing anchor ${hash}`);
};
for (const locale of ['en', 'fr']) {
  for (const [id, anchors] of Object.entries(legacy)) {
    const page = docs.resolve(id, locale).page;
    for (const anchor of anchors) assert.ok(hasAnchor(page, anchor), `Lost ${locale}/${id}/${anchor}`);
  }
  for (const page of docs.pages(locale)) {
    assert.ok(page.description && page.html.length > 100);
    assert.equal(page.kind === 'source', false);
    assert.doesNotMatch(page.html, /DocAI\.md|\.CyDocBuild|translation-report\.json/);
    for (const match of page.html.matchAll(/href="(#\/[^"?]+)/g)) validateRoute(match[1]);
    for (const match of page.html.matchAll(/(?:src|href)="(assets\/[^"#]+)"/g))
      await access(new URL('Documentation/DocData/' + match[1], root));
  }
  assert.ok(docs.search('MCP', locale, 10).some(result => result.page.id === 'automation'));
  const symptom = locale === 'en' ? 'destination exists' : 'destination existante';
  assert.ok(docs.search(symptom, locale, 10).some(r => r.page.id === 'troubleshooting' && r.anchor === 'recycling'));
}
assert.equal(docs.resolve('quickstart', 'en').page.parent, 'overview');
assert.equal(docs.resolve('sizes', 'en').page.parent, 'scanning');
assert.equal(docs.resolve('cpp-sdk', 'en').page.parent, 'automation');
assert.equal(docs.resolve('cpp-sdk', 'en').page.kind, 'api');
for (const id of ['overview', 'automation', 'sizes']) assert.equal(docs.resolve(id, 'en').page.kind, 'guide');

// Check real README/help destinations as well as the compiler's authored links.
for (const filename of ['README.md', 'README.fr.md']) {
  const content = await read(filename);
  for (const match of content.matchAll(/(?:\]\(|(?:src|href)=["'])([^"'()\s<>]+)/g)) {
    if (!/^(?:https?:|#)/.test(match[1])) await access(new URL(match[1].split('#')[0], root));
  }
  for (const match of content.matchAll(/Documentation\/Documentation\.html(#[^"\s)<>]+)?/g))
    if (match[1]) validateRoute(match[1]);
}
const platform = await read('src/platform.cpp');
assert.match(platform, /UrlCreateFromPathW/);
assert.match(platform, /cydoc_native::link/);
assert.match(platform, /L"Documentation"\s*\/\s*L"Documentation\.html"/);
for (const match of (await read('src/app.cpp')).matchAll(/\bhelp\("([^"]+)"\)/g))
  validateRoute(createLink({locale:'en', pageId:match[1]}));
assert.match(await read('CMakeLists.txt'), /copy_directory[^\n]*Documentation/);
assert.match(await read('tools/package.py'), /for name in \('Documentation'/);
const fileBase = pathToFileURL(fileURLToPath(new URL('Documentation/Documentation.html', root))).href;
const encodedBase = pathToFileURL('D:/CyDSize test/Édition #1/Documentation/Documentation.html').href;
assert.match(encodedBase, /%20/); assert.match(encodedBase, /%C3%89/); assert.match(encodedBase, /%23/);
for (const base of [fileBase, encodedBase]) {
  const url = createLink({locale:'fr', pageId:'overview', anchor:'getting-started'}, base);
  validateRoute(new URL(url).hash);
}
const html = await read('Documentation/Documentation.html');
assert.doesNotMatch(html, /<script[^>]+type=["']module|<(?:script|link)[^>]+(?:src|href)=["']https?:/i);
for (const match of html.matchAll(/(?:src|href)="(DocData\/[^"#]+)"/g))
  await access(new URL('Documentation/' + match[1], root));
for (const file of ['DocAI.md', 'DocData/CyDoc-MIT.txt', 'DocData/data.js', 'DocData/viewer.js', 'DocData/viewer.css', 'DocData/assets/cydsize.png', ...config.modules.map(name => `DocData/media-${name}.js`)])
  await access(new URL('Documentation/' + file, root));
await assert.rejects(access(new URL('Documentation/DocData/media-mesh.js', root)));
console.log(`PASS: ${manifest.pages.length} localized pages, EN/FR revisions and hierarchy, legacy anchors, section search, README/help routes and offline resources.`);
