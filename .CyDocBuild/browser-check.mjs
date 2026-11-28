// Real file:// smoke test. Uses a private headless Chrome profile, never the desktop.
import { spawn } from 'node:child_process';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

const root = new URL('../', import.meta.url);
const output = new URL('artifacts/cydoc-reader/', root);
await mkdir(output, {recursive:true});
const executable = process.env.CYDOC_CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe';
const chrome = spawn(executable, ['--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
  '--disable-extensions', '--disable-background-networking', '--remote-debugging-port=0',
  `--user-data-dir=${fileURLToPath(new URL('profile/', output))}`, 'about:blank'], {windowsHide:true, stdio:['ignore','ignore','pipe']});
let socket, nextId = 0;
const pending = new Map(), errors = [], requests = [], failures = [];
const send = (method, params = {}, sessionId) => new Promise((resolve,reject) => {
  const id = ++nextId;
  const timer = setTimeout(() => {pending.delete(id);reject(new Error(`CDP timeout: ${method}`));}, 15000);
  pending.set(id, {resolve,reject,timer});
  socket.send(JSON.stringify({id,method,params,...(sessionId ? {sessionId} : {})}));
});
try {
  const endpoint = await new Promise((resolve,reject) => {
    let stderr = '';
    const timer = setTimeout(() => reject(new Error('Chrome did not expose its debugging endpoint')), 15000);
    chrome.once('error', reject);
    chrome.once('exit', code => reject(new Error(`Chrome exited: ${code}`)));
    chrome.stderr.on('data', chunk => {
      stderr += chunk;
      const match = stderr.match(/DevTools listening on (ws:\/\/[^\s]+)/);
      if (match) {clearTimeout(timer);resolve(match[1]);}
    });
  });
  socket = new WebSocket(endpoint);
  await new Promise((resolve,reject) => {socket.addEventListener('open',resolve,{once:true});socket.addEventListener('error',reject,{once:true});});
  socket.addEventListener('message', event => {
    const message = JSON.parse(event.data);
    if (message.id) {
      const call = pending.get(message.id); if (!call) return;
      clearTimeout(call.timer);pending.delete(message.id);
      if (message.error) call.reject(new Error(JSON.stringify(message.error))); else call.resolve(message.result);
    } else {
      if (message.method === 'Runtime.exceptionThrown') errors.push(message.params.exceptionDetails);
      if (message.method === 'Network.requestWillBeSent') requests.push(message.params.request.url);
      if (message.method === 'Network.loadingFailed') failures.push(message.params);
    }
  });
  const {targetId} = await send('Target.createTarget',{url:'about:blank'});
  const {sessionId} = await send('Target.attachToTarget',{targetId,flatten:true});
  const page = (method, params) => send(method,params,sessionId);
  await page('Page.enable');await page('Runtime.enable');await page('Network.enable');
  await page('Network.setBlockedURLs',{urls:['http://*','https://*']});
  const evaluate = async expression => {
    const result = await page('Runtime.evaluate',{expression,awaitPromise:true,returnByValue:true});
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.text + ': ' + result.exceptionDetails.exception?.description);
    return result.result.value;
  };
  const waitFor = async expression => {
    for (let i = 0; i < 80; i++) {
      if (await evaluate(expression)) return;
      await new Promise(resolve => setTimeout(resolve,50));
    }
    throw new Error(`Not ready: ${expression}`);
  };
  const click = selector => evaluate(`document.querySelector(${JSON.stringify(selector)}).click()`);
  const key = async (name, modifiers=0) => {
    const code = name==='Escape'?'Escape':name==='k'?'KeyK':name;
    const virtualKey = name==='Escape'?27:name==='k'?75:0;
    await page('Input.dispatchKeyEvent',{type:'rawKeyDown',key:name,code,modifiers,windowsVirtualKeyCode:virtualKey,nativeVirtualKeyCode:virtualKey});
    await page('Input.dispatchKeyEvent',{type:'keyUp',key:name,code,modifiers,windowsVirtualKeyCode:virtualKey,nativeVirtualKeyCode:virtualKey});
  };
  const base = new URL('Documentation/Documentation.html',root).href;
  const navigate = async route => {
    await page('Page.navigate',{url:base+'#/'+route});
    await waitFor(`location.hash===${JSON.stringify('#/'+route)} && !!document.querySelector('article.prose') && document.querySelector('article.prose').lang===${JSON.stringify(route.split('/')[0])}`);
  };
  const screenshot = async filename => {
    const {data} = await page('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});
    await writeFile(new URL(filename,output),Buffer.from(data,'base64'));
  };
  const manifest = JSON.parse(await readFile(new URL('Documentation/DocData/manifest.json',root),'utf8'));
  await page('Emulation.setDeviceMetricsOverride',{width:1440,height:1000,deviceScaleFactor:1,mobile:false});
  for (const entry of manifest.pages) {
    await navigate(`${entry.locale}/${entry.id}`);
    await waitFor(`document.querySelector('h1')?.textContent===${JSON.stringify(entry.title)}`);
    assert.equal(await evaluate(`document.querySelector('.page-breadcrumb [aria-current="page"]').textContent`),entry.title);
    assert.equal(await evaluate('document.documentElement.scrollWidth <= innerWidth'),true,`${entry.locale}/${entry.id} overflows`);
  }
  await navigate('en/overview/getting-started');
  await click('.pagination-next');await waitFor(`location.hash==='#/en/quickstart'`);
  await navigate('en/sizes/map');
  await evaluate(`const select=document.querySelector('.locale-control select');select.value='fr';select.dispatchEvent(new Event('change',{bubbles:true}));`);
  await waitFor(`location.hash==='#/fr/sizes/map' && !!document.querySelector('#map')`);
  assert.equal(await evaluate(`document.querySelector('.page-breadcrumb').textContent.includes('Lancer une analyse')`),true);
  await click('.diagram-expand');
  assert.equal(await evaluate(`document.querySelector('.diagram-dialog').open`),true);
  await screenshot('diagram-fr.png');
  await key('Escape');await waitFor(`!document.querySelector('.diagram-dialog').open`);
  await navigate('fr/recycle-bin/queue');await click('.diagram-expand');
  await screenshot('recycle-diagram-fr.png');await key('Escape');
  await navigate('en/quickstart');await key('k',2);
  await waitFor(`document.querySelector('.search-dialog').open`);
  await evaluate(`const input=document.querySelector('.search-form input');input.value='destination exists';input.dispatchEvent(new Event('input',{bubbles:true}));`);
  await waitFor(`!!document.querySelector('.search-result[href="#/en/troubleshooting/recycling"]')`);
  await click('.search-result[href="#/en/troubleshooting/recycling"]');await waitFor(`location.hash==='#/en/troubleshooting/recycling'`);
  await navigate('en/overview/explore');await waitFor(`!!document.querySelector('.cy-image [data-action="expand"]')`);
  await waitFor(`Array.from(document.querySelectorAll('.cy-image img')).every(i=>i.complete && i.naturalWidth>0)`);
  await click('.cy-image [data-action="expand"]');await waitFor(`!!document.querySelector('.cy-image.media-expanded')`);
  await key('Escape');await waitFor(`!document.querySelector('.media-expanded')`);
  await navigate('fr/overview/explore');await waitFor(`!!document.querySelector('.cy-image [data-action="expand"]')`);
  await waitFor(`Array.from(document.querySelectorAll('.cy-image img')).every(i=>i.complete && i.naturalWidth>0)`);
  await navigate('en/automation/choose');await waitFor(`!!document.querySelector('.graph-text-view')`);
  await navigate('en/recycle-bin/queue');await click('.diagram-expand');await key('Escape');
  await navigate('fr/automation/choose');await waitFor(`!!document.querySelector('.graph-text-view')`);
  assert.equal(await evaluate(`document.querySelector('.cy-graph').classList.contains('is-exploring')`),false);
  await click('.graph-text-view summary');await waitFor(`document.querySelectorAll('.graph-node-list>li').length===4`);
  await click('[data-graph="explore"]');assert.equal(await evaluate(`document.querySelector('.cy-graph').classList.contains('is-exploring')`),true);
  await key('Escape');assert.equal(await evaluate(`document.querySelector('.cy-graph').classList.contains('is-exploring')`),false);
  await screenshot('graph-fr.png');
  await navigate('en/quickstart');await click('[data-set-theme="light"]');
  await screenshot('quickstart-en.png');
  await page('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:true});
  for (const route of ['fr/overview','fr/quickstart','fr/sizes/map','fr/recycle-bin/queue','fr/automation/choose','fr/troubleshooting']) {
    await navigate(route);
    assert.equal(await evaluate('document.documentElement.scrollWidth <= innerWidth'),true,`Narrow overflow: ${route}`);
  }
  await navigate('fr/quickstart');await click('[data-menu]');
  assert.equal(await evaluate(`document.querySelector('#app').classList.contains('menu-open')`),true);
  await key('Escape');await screenshot('quickstart-fr-narrow.png');
  await click('[data-set-theme="nord"]');
  assert.equal(await evaluate(`document.querySelector('#app').dataset.theme`),'nord');
  await screenshot('quickstart-fr-narrow-dark.png');
  assert.deepEqual(errors,[], 'Browser JavaScript exceptions');
  assert.deepEqual(failures,[], 'Failed local resources');
  assert.deepEqual(requests.filter(url=>/^https?:/.test(url)),[], 'Unexpected remote runtime request');
  console.log(`PASS: file:// Chrome, ${manifest.pages.length} localized pages; routes, learning path, language/anchor retention, search, image, diagrams, graph text/exploration, Escape, narrow layouts and themes. No remote requests or failed local resources.`);
} finally {
  if (socket?.readyState===WebSocket.OPEN) {await send('Browser.close').catch(()=>{});socket.close();}
  for (const call of pending.values()) clearTimeout(call.timer);
  chrome.kill();
}
