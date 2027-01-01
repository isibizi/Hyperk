#!/usr/bin/env node
// Browser test for the menu wrapper, the daylight page and its update button.
// Run it before every release:
//
//     python3 test/web/extract_stock_pages.py 0.0.6 /tmp/stock
//     node test/web/menu_test.js /tmp/stock [directory for screenshots]
//
// A small server stands in for the device. It answers the way the firmware does
// (src/daylight.cpp): the wrapper for the three stock pages, the untouched stock
// page when the request carries "raw", the daylight page and its API. The pages
// themselves are the real ones: the stock pages unpacked from the backend
// library, the daylight page and the wrapper read from include/daylight_page.h.
// Nothing outside this machine is contacted, GitHub is replaced by test data.

const http = require('http');
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const root = path.resolve(__dirname, '..', '..');
const stockDir = process.argv[2];
const shotDir = process.argv[3] || null;
if (!stockDir || !fs.existsSync(path.join(stockDir, 'index.html'))) {
  console.error('usage: node menu_test.js <directory with the unpacked stock pages> [screenshot directory]');
  process.exit(2);
}

const RUNNING_BUILD = 'daylight-v17';
const MAIN = 8931;        // plays port 80 with the hook in place
const MAIN_PLAIN = 8932;  // plays port 80 of a device where the hook did not take
const FALLBACK = 8080;    // the page insists on this number

// ---- the pages, assembled the way the compiler glues the string literals ----
function fromHeader(delimiter) {
  const text = fs.readFileSync(path.join(root, 'include', 'daylight_page.h'), 'utf8');
  const open = 'R"' + delimiter + '(', close = ')' + delimiter + '"';
  let page = '', at = text.indexOf(open);
  while (at >= 0) {
    const end = text.indexOf(close, at);
    page += text.slice(at + open.length, end);
    at = text.indexOf(open, end);
    if (at >= 0) {
      const glue = text.slice(end + close.length, at);
      if (glue.includes(';')) break;   // next literal belongs to another page
      for (const token of glue.match(/APP_VERSION|HYPERK_DAYLIGHT_BUILD|"[^"]*"/g) || []) {
        page += token === 'APP_VERSION' ? '0.0.6' : token === 'HYPERK_DAYLIGHT_BUILD' ? RUNNING_BUILD : token.slice(1, -1);
      }
    }
  }
  return page;
}
const DAYLIGHT_PAGE = fromHeader('HTML');
const SHELL_PAGE = fromHeader('SHELL');

// ---- the stand-in device ----
const state = { posts: [], ota: [], uploads: [], fallbackHits: 0, paused: 0, events: [], crash: '', gets: [] };
const config = { enabled: true, lat: 48.137, lon: 11.575, label: 'Munich, Bavaria, Germany', altitude: -6, riseOffset: 0, setOffset: 0, override: 'auto', ntp: 'pool.ntp.org', menu: false };
// the hooked device has the menu entry switched on, the other one has not
const status = (hooked) => JSON.stringify({ config: Object.assign({}, config, hooked ? { menu: true } : {}), menuActive: !!hooked, crash: !hooked && !!state.crash, timeSynced: true, now: 1798800000, state: 'night', blocked: false, reason: 'night',
  sunrise: 1798786800, sunset: 1798819200, nextChange: 1798786800, sim: false, fw: '0.0.6', build: RUNNING_BUILD, uptime: 100, freeHeap: 30000 });
const stockConfig = { config: { board: 'esp8266', architecture: 'ESP8266', version: '0.0.6', apMode: false, segments: [], deviceName: 'hyperk' } };
const stats = { UPTIME: 2794, LIVE: 1, VERSION: '0.0.6', DEVICE: 'hyperk', IP: '10.0.0.2', RSSI: -66, HEAP: 30000, ARCH: 'ESP8266', FPS: 39, SKIPPED: 6, LED_DRIVERS: [[0, 0]] };

const TYPES = { '.html': 'text/html', '.js': 'application/javascript', '.css': 'text/css' };

function body(req) {
  return new Promise((resolve) => { const parts = []; req.on('data', (c) => parts.push(c)); req.on('end', () => resolve(Buffer.concat(parts))); });
}

function device({ hooked, fallback }) {
  return http.createServer(async (req, res) => {
    const url = new URL(req.url, 'http://device');
    const send = (code, type, data, extra) => { res.writeHead(code, Object.assign({ 'Content-Type': type }, extra || {})); res.end(data); };
    const cors = () => {
      const origin = req.headers.origin;
      return origin === 'http://localhost:' + MAIN_PLAIN ? { 'Access-Control-Allow-Origin': origin } : {};
    };
    let p = url.pathname;
    if (req.method === 'GET' && hooked) state.gets.push(url.pathname + url.search);

    if (fallback) {
      state.fallbackHits++;
      if (req.method === 'OPTIONS') return send(204, 'text/plain', '', Object.assign({ 'Access-Control-Allow-Methods': 'GET, POST, OPTIONS', 'Access-Control-Allow-Headers': 'Content-Type' }, cors()));
      if (p === '/') return send(200, 'text/html', DAYLIGHT_PAGE);
    }

    if (hooked || fallback) {
      if (p === '/api/ping') return send(200, 'text/plain', 'ok', cors());
      if (p === '/api/daylight' && req.method === 'GET') return send(200, 'application/json', status(hooked), cors());
      if (p === '/api/daylight' && req.method === 'POST') {
        const form = new URLSearchParams((await body(req)).toString());
        state.posts.push({ port: req.socket.localPort, form: Object.fromEntries(form) });
        for (const [k, v] of form) if (k in config) config[k] = (v === 'true') ? true : (v === 'false') ? false : v;
        return send(200, 'application/json', '{"ok":true}', cors());
      }
      if (p === '/api/daylight_crash') return send(200, 'text/plain', hooked ? '' : state.crash, cors());
      if (p === '/api/daylight_pause' && req.method === 'POST') {
        state.paused = Number(new URLSearchParams((await body(req)).toString()).get('seconds'));
        state.events.push('pause ' + state.paused);
        return send(200, 'application/json', '{"ok":true}', cors());
      }
      if (p === '/api/daylight_update' && req.method === 'POST') {
        state.events.push('upload while ' + (state.paused ? 'paused' : 'streaming'));
        state.uploads.push({ port: req.socket.localPort, bytes: (await body(req)).length });
        return send(200, 'text/plain', 'Firmware written. The device is rebooting.', cors());
      }
    }
    if (fallback) return send(404, 'text/plain', 'Not found');

    if (hooked) {
      if (p === '/') p = '/index.html';                               // the rewrite
      if (p === '/daylight.html') return send(200, 'text/html', DAYLIGHT_PAGE, { 'Cache-Control': 'no-cache' });
      if (['/index.html', '/settings.html', '/stats.html'].includes(p) && !url.searchParams.has('raw')) {
        return send(200, 'text/html', SHELL_PAGE, { 'Cache-Control': 'no-cache' });
      }
    }

    // ---- from here on: what the closed backend answers ----
    if (p === '/api/get_current_config') return send(200, 'application/json', JSON.stringify(stockConfig));
    if (p === '/api/stats') return send(200, 'application/json', JSON.stringify(stats));
    if (p === '/ota' && req.method === 'POST') {
      const data = await body(req);
      state.events.push('ota while ' + (state.paused ? 'paused' : 'streaming'));
      state.ota.push({ name: req.headers['hyperk-ota-firmware-name'], size: req.headers['hyperk-ota-firmware-size'], hasPayload: data.includes(FIRMWARE) });
      return send(200, 'text/plain', 'OK');
    }
    if (p === '/') p = '/index.html';
    if (p === '/daylight.html') return send(200, 'text/html', DAYLIGHT_PAGE, { 'Cache-Control': 'public, max-age=31536000, immutable' });
    if (p === '/css/hyperk_OSS.css') return send(200, 'text/css', fs.readFileSync(path.join(root, 'data', 'css', 'pico.min.css')));
    const file = path.join(stockDir, p);
    if (file.startsWith(stockDir) && fs.existsSync(file) && fs.statSync(file).isFile()) {
      return send(200, TYPES[path.extname(file)] || 'application/octet-stream', fs.readFileSync(file), { 'Cache-Control': 'public, max-age=31536000, immutable' });
    }
    send(404, 'text/plain', 'Not found');
  });
}

// ---- what GitHub would serve from the firmware branch ----
const FIRMWARE = Buffer.from('HYPERK-TEST-FIRMWARE-'.repeat(2000));
let manifest = null;
async function fakeGithub(page) {
  await page.route('https://raw.githubusercontent.com/**', (route) => {
    const name = decodeURIComponent(new URL(route.request().url()).pathname.split('/').pop());
    const headers = { 'Access-Control-Allow-Origin': '*' };
    if (name === 'latest.json') return route.fulfill({ status: 200, contentType: 'application/json', headers, body: JSON.stringify(manifest) });
    if (manifest.files.some((f) => f.name === name)) return route.fulfill({ status: 200, contentType: 'application/octet-stream', headers, body: FIRMWARE });
    route.fulfill({ status: 404, headers, body: 'Not found' });
  });
}

// ---- checks ----
let failed = 0, passed = 0;
function check(what, ok, detail) {
  if (ok) { passed++; console.log('  ok    ' + what); }
  else { failed++; console.log('  FAIL  ' + what + (detail !== undefined ? '  -> ' + JSON.stringify(detail) : '')); }
}
const menu = (page) => page.$$eval('nav ul:last-of-type li a', (links) => links.map((a) => a.textContent.trim()));
const FULL_MENU = ['Home', 'Settings', 'Stats', 'Daylight'];
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

async function shot(page, name) {
  if (shotDir) { fs.mkdirSync(shotDir, { recursive: true }); await page.screenshot({ path: path.join(shotDir, name + '.png') }); }
}

(async () => {
  const servers = [device({ hooked: true }).listen(MAIN), device({ hooked: false }).listen(MAIN_PLAIN), device({ fallback: true }).listen(FALLBACK)];
  const browser = await chromium.launch();
  const context = await browser.newContext({ viewport: { width: 430, height: 900 }, deviceScaleFactor: shotDir ? 2 : 1 });
  const page = await context.newPage();
  const problems = [];
  page.on('pageerror', (e) => problems.push('page error: ' + e.message));
  page.on('console', (m) => { if (m.type() === 'error') problems.push('console: ' + m.text()); });
  page.on('dialog', (d) => d.accept());
  await fakeGithub(page);
  const base = 'http://localhost:' + MAIN;

  console.log('Menu on the stock pages');
  for (const [address, heading] of [['/', 'Welcome to Hyperk Controller'], ['/index.html?v=0.0.6', 'Welcome to Hyperk Controller'], ['/settings.html?v=0.0.6', 'Settings'], ['/stats.html', 'System Statistics']]) {
    await page.goto(base + address, { waitUntil: 'networkidle' });
    check(address + ' shows Home, Settings, Stats, Daylight', same(await menu(page), FULL_MENU), await menu(page));
    check(address + ' still shows the stock page', (await page.textContent('h1')).trim() === heading, await page.textContent('h1'));
  }

  console.log('Stock pages keep working inside the wrapper');
  await page.goto(base + '/stats.html', { waitUntil: 'networkidle' });
  check('Stats fills in its values', (await page.textContent('#stat-arch')).trim() === 'ESP8266', await page.textContent('#stat-arch'));
  await shot(page, '1-stats');
  await page.goto(base + '/settings.html', { waitUntil: 'networkidle' });
  check('Settings loads the device configuration', await page.isVisible('#ota_page'));
  await page.evaluate(() => { document.getElementById('ota_page').open = true; });
  await page.waitForFunction(() => /0\.0\.6/.test(document.getElementById('firmware_version_info')?.textContent || ''), null, { timeout: 5000 }).catch(() => {});
  check('Settings loads its sub pages and their scripts', /0\.0\.6/.test(await page.textContent('#firmware_version_info').catch(() => '')));
  await shot(page, '2-settings');

  console.log('Switching back and forth');
  await page.goto(base + '/', { waitUntil: 'networkidle' });
  await page.click('nav a:text-is("Daylight")');
  await page.waitForSelector('#stState');
  await page.waitForFunction(() => document.getElementById('stState').textContent === 'dark');
  check('Daylight opens without a port', new URL(page.url()).port === String(MAIN) && new URL(page.url()).pathname === '/daylight.html', page.url());
  check('Daylight shows the same menu', same(await menu(page), FULL_MENU), await menu(page));
  check('Daylight fills in the stored place', (await page.inputValue('#label')) === 'Munich, Bavaria, Germany');
  for (const target of ['Settings', 'Stats', 'Home']) {
    await page.click('nav a:text-is("' + target + '")');
    await page.waitForLoadState('networkidle');
    check('from Daylight to ' + target + ' and the menu is complete', same(await menu(page), FULL_MENU) && !page.url().includes(':' + FALLBACK), page.url());
    await page.click('nav a:text-is("Daylight")');
    await page.waitForFunction(() => document.getElementById('stState')?.textContent === 'dark');
  }

  console.log('Pages the browser kept from before the entry was switched on');
  const kept = ['/', '/index.html?v=0.0.6', '/settings.html?v=0.0.6', '/stats.html?v=0.0.6', '/index.html?d=1'];
  await page.waitForFunction(() => localStorage.getItem('hyperkDaylightMenu') === 'on');
  await new Promise((r) => setTimeout(r, 1500));
  check('are fetched again once, so they show the entry', kept.every((u) => state.gets.includes(u)), kept.filter((u) => !state.gets.includes(u)));
  const links = await page.$$eval('nav ul:last-of-type li a', (a) => a.map((x) => x.getAttribute('href')));
  check('menu links use their own address', links.slice(0, 3).every((h) => /\?m=1$/.test(h)), links);
  state.gets.length = 0;
  await page.reload({ waitUntil: 'networkidle' });
  await page.waitForFunction(() => document.getElementById('stState').textContent === 'dark');
  await new Promise((r) => setTimeout(r, 800));
  check('and not on every visit', !state.gets.includes('/stats.html?v=0.0.6'), state.gets);

  console.log('Saving on the daylight page');
  state.fallbackHits = 0;
  await page.selectOption('#altitude', '-12');
  await page.click('#rulesBtn');
  await page.waitForFunction(() => document.getElementById('rulesMsg').textContent === 'Saved.');
  const post = state.posts[state.posts.length - 1];
  check('rules are saved through the normal address', post && post.port === MAIN && post.form.altitude === '-12', post);
  check('port 8080 was not used', state.fallbackHits === 0, state.fallbackHits);

  console.log('Update button');
  check('shows the running version and the board', (await page.textContent('#otaRunning')) === '0.0.6 / ' + RUNNING_BUILD && (await page.textContent('#otaBoard')) === 'ESP8266 (esp8266)', [await page.textContent('#otaRunning'), await page.textContent('#otaBoard')]);
  const files = ['esp32', 'esp32-eth01', 'esp32s3', 'esp8266'].map((b) => ({ name: 'OTA_Hyperk_0.0.6_' + b + '.bin', size: FIRMWARE.length }));

  manifest = { tag: RUNNING_BUILD, files };
  await page.click('#otaCheckBtn');
  await page.waitForFunction(() => !/Checking/.test(document.getElementById('otaMsg').textContent));
  check('same release: up to date, nothing to install', /Up to date/.test(await page.textContent('#otaMsg')) && !(await page.isVisible('#otaInstallBtn')), await page.textContent('#otaMsg'));

  manifest = { tag: 'daylight-v18', files: files.filter((f) => !f.name.includes('esp8266')) };
  await page.click('#otaCheckBtn');
  await page.waitForFunction(() => !/Checking/.test(document.getElementById('otaMsg').textContent));
  check('release without this board: says so, nothing to install', /no firmware for this board/.test(await page.textContent('#otaMsg')) && !(await page.isVisible('#otaInstallBtn')), await page.textContent('#otaMsg'));

  manifest = { tag: 'daylight-v18', files };
  await page.click('#otaCheckBtn');
  await page.waitForSelector('#otaInstallBtn', { state: 'visible' });
  check('newer release: offered', /New update available: daylight-v18/.test(await page.textContent('#otaMsg')), await page.textContent('#otaMsg'));
  await page.evaluate(() => document.getElementById('otaBox').scrollIntoView());
  await shot(page, '3-update-available');
  await page.click('#otaInstallBtn');
  await page.waitForFunction(() => /successful|failed|lost/i.test(document.getElementById('otaMsg').textContent));
  const ota = state.ota[0];
  check('the file for this board is sent to the stock update address', ota && ota.name === 'OTA_Hyperk_0.0.6_esp8266.bin' && ota.size === String(FIRMWARE.length) && ota.hasPayload, ota);
  check('the LED stream is paused before the upload starts', same(state.events, ['pause 240', 'ota while paused']), state.events);
  check('success is reported', /Update successful/.test(await page.textContent('#otaMsg')), await page.textContent('#otaMsg'));

  manifest = { tag: 'daylight-v18', files: files.map((f) => ({ name: f.name, size: f.size + 1 })) };
  await page.click('#otaCheckBtn');
  await page.waitForSelector('#otaInstallBtn', { state: 'visible' });
  await page.click('#otaInstallBtn');
  await page.waitForFunction(() => /successful|failed|lost/i.test(document.getElementById('otaMsg').textContent));
  check('a damaged download is not sent to the device', state.ota.length === 1 && /size mismatch/.test(await page.textContent('#otaMsg')), await page.textContent('#otaMsg'));
  await page.waitForFunction(() => true); await new Promise((r) => setTimeout(r, 300));
  check('and the LED stream is released again', state.paused === 0, state.events);

  console.log('Upload by hand');
  state.events.length = 0;
  await page.setInputFiles('#fwFile', { name: 'OTA_Hyperk_0.0.6_esp8266.bin', mimeType: 'application/octet-stream', buffer: FIRMWARE });
  await page.click('#fwBtn');
  await page.waitForFunction(() => /Done|Failed|lost/.test(document.getElementById('fwMsg').textContent));
  check('pauses the LED stream first', same(state.events, ['pause 240', 'upload while paused']), state.events);
  check('goes through the normal address', state.uploads.length === 1 && state.uploads[0].port === MAIN && state.uploads[0].bytes > FIRMWARE.length, state.uploads);

  check('no script errors so far', problems.length === 0, problems);
  problems.length = 0;

  console.log('If the wrapper cannot load the stock page');
  await page.route('**/*raw=1', (route) => (route.request().resourceType() === 'fetch' ? route.abort() : route.continue()));
  await page.goto(base + '/settings.html', { waitUntil: 'networkidle' });
  check('the untouched stock page opens instead', same(await menu(page), ['Home', 'Settings', 'Stats']) && (await page.textContent('h1')).trim() === 'Settings', [page.url(), await menu(page)]);
  await page.unroute('**/*raw=1');
  problems.length = 0;   // the aborted request is reported as an error, which is the point

  console.log('If the hook into port 80 did not take');
  const plain = 'http://localhost:' + MAIN_PLAIN;
  await page.goto(plain + '/', { waitUntil: 'networkidle' });
  check('the stock interface is unchanged', same(await menu(page), ['Home', 'Settings', 'Stats']), await menu(page));
  await page.goto(plain + '/daylight.html', { waitUntil: 'networkidle' });
  await page.waitForFunction(() => document.getElementById('stState').textContent === 'dark', null, { timeout: 5000 }).catch(() => {});
  check('the daylight page falls back to the API on port 8080', (await page.textContent('#stState')) === 'dark', await page.textContent('#stState'));
  check('the menu switch is off and no failure is reported', !(await page.isChecked('#menu')) && !(await page.isVisible('#menuCrash')));
  await page.waitForSelector('#otaBox', { state: 'visible', timeout: 5000 }).catch(() => {});
  check('the update button is offered all the same', (await page.isVisible('#otaBox')) && (await page.textContent('#otaBoard')) === 'ESP8266 (esp8266)');
  manifest = { tag: 'daylight-v18', files };
  state.events.length = 0; state.ota.length = 0;
  await page.click('#otaCheckBtn');
  await page.waitForSelector('#otaInstallBtn', { state: 'visible' });
  await page.click('#otaInstallBtn');
  await page.waitForFunction(() => /successful|failed|lost/i.test(document.getElementById('otaMsg').textContent));
  check('and installs with the LED stream paused', same(state.events, ['pause 240', 'ota while paused']) && state.ota.length === 1 && /Update successful/.test(await page.textContent('#otaMsg')), [state.events, await page.textContent('#otaMsg')]);

  console.log('Menu switch');
  await page.check('#menu');
  await page.click('#menuBtn');
  await page.waitForFunction(() => /^Saved|^Error/.test(document.getElementById('menuMsg').textContent));
  const menuPost = state.posts[state.posts.length - 1];
  check('switching it on is sent to the device', menuPost && menuPost.form.menu === 'true' && /restarts/.test(await page.textContent('#menuMsg')), menuPost);
  config.menu = false;   // the device took it back after a crash
  state.crash = 'crash: Fatal exception:28 flag:2 (EXCEPTION) epc1:0x40201234 | 0.0.6 daylight-v20';
  await page.goto(plain + '/daylight.html', { waitUntil: 'networkidle' });
  await page.waitForSelector('#menuCrash', { state: 'visible', timeout: 5000 }).catch(() => {});
  check('a failed trial is shown with its reason', (await page.isVisible('#menuCrash')) && (await page.textContent('#menuCrashText')) === state.crash && !(await page.isChecked('#menu')), await page.textContent('#menuCrashText'));
  state.crash = '';
  await page.goto('http://localhost:' + FALLBACK + '/', { waitUntil: 'networkidle' });
  await page.waitForFunction(() => document.getElementById('stState').textContent === 'dark', null, { timeout: 5000 }).catch(() => {});
  check('the page on port 8080 itself works', (await page.textContent('#stState')) === 'dark' && same(await menu(page), FULL_MENU));
  // The missing ping is how the page notices. The page on 8080 takes its stylesheet
  // from port 80 of the device, where nothing listens on this machine.
  problems.splice(0, problems.length, ...problems.filter((p) => !/api\/ping|404|ERR_CONNECTION_REFUSED/.test(p)));
  check('no script errors', problems.length === 0, problems);

  await browser.close();
  servers.forEach((s) => s.close());
  console.log('\n' + passed + ' passed, ' + failed + ' failed');
  process.exit(failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
