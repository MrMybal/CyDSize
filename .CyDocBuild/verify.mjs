import { readFile, access } from 'node:fs/promises';
import { createDocumentation, createLink, parseLink, hasAnchor } from '../external/CyDoc/dist/index.js';
import assert from 'node:assert/strict';
const manifest = JSON.parse(await readFile(new URL('../Documentation/DocData/manifest.json', import.meta.url), 'utf8'));
const docs = createDocumentation(manifest);
assert.deepEqual(docs.availableLocales().map(locale => locale.code).sort(), ['en', 'fr']);
for (const locale of ['en', 'fr']) {
  for (const id of ['overview', 'scanning', 'sizes', 'automation', 'cpp-sdk', 'recycle-bin']) {
    const resolved = docs.resolve(id, locale);
    assert.equal(resolved.page.locale, locale);
    assert.ok(resolved.page.html.length > 100);
  }
  const overview = docs.resolve('overview', locale).page;
  assert.ok(hasAnchor(overview, 'getting-started'));
  assert.ok(hasAnchor(docs.resolve('automation', locale).page, 'assistant'));
  assert.ok(hasAnchor(docs.resolve('sizes', locale).page, 'map'));
  assert.ok(docs.search('MCP', locale, 10).some(result => result.page.id === 'automation'));
  const link = createLink({locale, pageId:'overview', anchor:'getting-started'}, 'file:///D:/CyDSize/Documentation/Documentation.html');
  assert.equal(parseLink(link.slice(link.indexOf('#'))).anchor, 'getting-started');
}
for (const file of ['Documentation.html', 'DocData/data.js', 'DocData/viewer.js', 'DocData/viewer.css', 'DocData/assets/cydsize.png'])
  await access(new URL('../Documentation/' + file, import.meta.url));
console.log('PASS: 12 manual pages, complete EN/FR coverage, search, explicit anchors, routes and offline export files.');
