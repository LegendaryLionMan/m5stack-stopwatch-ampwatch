const assert = require('node:assert/strict');
const { existsSync } = require('node:fs');
const path = require('node:path');
const { test } = require('node:test');
const { pathToFileURL } = require('node:url');
const { chromium } = require('playwright-core');

const watchUrl = 'http://192.168.4.1';
const ownerHub = pathToFileURL(path.resolve(__dirname, '../../quick-reference.html')).href;

function findChrome() {
  const executablePath = process.env.STOPWATCH_CHROME || [
    process.env.ProgramFiles && path.join(process.env.ProgramFiles, 'Google/Chrome/Application/chrome.exe'),
    process.env['ProgramFiles(x86)'] && path.join(process.env['ProgramFiles(x86)'], 'Microsoft/Edge/Application/msedge.exe'),
    '/usr/bin/chromium',
    '/usr/bin/chromium-browser',
    '/usr/bin/google-chrome'
  ].find(candidate => candidate && existsSync(candidate));
  assert.ok(executablePath, 'Install Chrome or Edge, or set STOPWATCH_CHROME.');
  return executablePath;
}

test('AMP Watch owner hub recovers cleanly after rejected hotspot keys and preserves newer sessions', async () => {
  const browser = await chromium.launch({ executablePath: findChrome() });
  try {
    const page = await browser.newPage();
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    const requests = [];
    let currentKey = 'FIRST-KEY';
    let rejectionStatus = 401;
    let rejectionError = null;
    let battery = 67;
    let pendingOldRequests;

    await page.route(watchUrl + '/api/**', async route => {
      const request = route.request();
      const endpoint = new URL(request.url()).pathname;
      const token = request.headers()['x-setup-token'];
      const method = request.method();
      const headers = {
        'access-control-allow-origin': '*',
        'access-control-allow-headers': 'x-setup-token,content-type',
        'access-control-allow-methods': 'GET,POST,OPTIONS'
      };
      if (method === 'OPTIONS') return route.fulfill({ status: 204, headers });
      requests.push({ method, endpoint, token });
      if (pendingOldRequests && token === 'NEW-KEY') await pendingOldRequests;
      if (token !== currentKey) {
        const body = rejectionError ? { ok: false, error: rejectionError } : { ok: false };
        return route.fulfill({ status: rejectionStatus, headers, json: body });
      }
      const data = {
        '/api/status': {
          ok: true,
          bat_valid: true,
          bat_pct: battery,
          bat_mv: 4000,
          coredump: true,
          fw_version: '1.2.6',
          radio_status: 'PLAY',
          station_name: 'FIP JAZZ',
          radio_codec: 'MP3',
          radio_bitrate: 128,
          radio_volume: 65
        },
        '/api/config': { ok: true, city: 'TEST', wifi_networks: [] },
        '/api/scan': { ok: true, aps: [] },
        '/api/logs': { ok: true, logs: [`session ${battery}`] },
        '/api/action': { ok: true }
      }[endpoint];
      return route.fulfill({ headers, json: data });
    });

    await page.goto(ownerHub);
    const setup = page.getByRole('tab', { name: 'Stations & Setup' });
    const live = page.getByRole('tab', { name: 'Live Radio & Logs' });
    const button = name => page.getByRole('button', { name, exact: true });
    const connect = async key => {
      await setup.click();
      await page.locator('#http-token').fill(key);
      await page.locator('button[onclick="connectHttp()"]').click();
    };
    const waitForText = (id, text) => page.waitForFunction(
      ([elementId, expected]) => document.getElementById(elementId).textContent.includes(expected),
      [id, text]
    );

    await connect(currentKey);
    await live.click();
    await waitForText('live-logs', 'session 67');
    assert.match(await page.locator('#t-bat').textContent(), /^67%/);
    assert.equal(await page.locator('#t-fw').textContent(), 'v1.2.6');

    currentKey = 'NEW-KEY';
    battery = 82;
    await button('Refresh Status & Logs').click();
    await waitForText('conn-badge', 'Not connected');
    assert.equal(await page.locator('#http-token').inputValue(), '');
    assert.equal(await page.locator('#t-bat').textContent(), '--');
    assert.equal(await page.locator('#t-fw').textContent(), '--');
    assert.match(await page.locator('#live-logs').textContent(), /Enter the Setup Key/);
    assert.equal(await page.locator('#btn-erase-core').isVisible(), false);

    // 403 ap_only preserves Setup Key.
    rejectionStatus = 403;
    rejectionError = 'ap_only';
    await connect('KEEP-THIS-KEY');
    await waitForText('setup-msg', 'SoftAP');
    assert.equal(await page.locator('#http-token').inputValue(), 'KEEP-THIS-KEY');

    // Wrong key clears input, valid reconnect restores live status + actions.
    rejectionError = null;
    await connect('WRONG-KEY');
    await page.waitForFunction(() => document.getElementById('http-token').value === '');
    await connect(currentKey);
    await live.click();
    await waitForText('live-logs', 'session 82');
    await button('Test Beep').click();
    await waitForText('setup-msg', 'Sent watch command: beep');

    // Stale rejected response must not clobber a newer session.
    let releaseOldRequests;
    pendingOldRequests = new Promise(resolve => { releaseOldRequests = resolve; });
    const oldRequest = page.waitForRequest(request =>
      request.url() === watchUrl + '/api/status' && request.headers()['x-setup-token'] === currentKey
    );
    await button('Refresh Status & Logs').click();
    await oldRequest;
    currentKey = 'NEXT-KEY';
    battery = 91;
    await connect(currentKey);
    await live.click();
    await waitForText('live-logs', 'session 91');
    const lateRejection = page.waitForResponse(response => response.status() === 403);
    releaseOldRequests();
    await lateRejection;
    assert.match(await page.locator('#conn-badge').textContent(), /^HTTP/);
    assert.match(await page.locator('#t-bat').textContent(), /^91%/);
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
});

test('AMP Watch owner hub supports keyboard shortcuts and interactive Tab 4 simulator', async () => {
  const browser = await chromium.launch({ executablePath: findChrome() });
  try {
    const page = await browser.newPage();
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    await page.goto(ownerHub);

    await page.keyboard.press('Alt+2');
    assert.equal(await page.locator('#tab-setup').evaluate(el => el.classList.contains('active')), true);
    await page.keyboard.press('Alt+4');
    assert.equal(await page.locator('#tab-sim').evaluate(el => el.classList.contains('active')), true);
    await page.waitForTimeout(100);
    const nonBlack = await page.evaluate(() => {
      const c = document.getElementById('sim-canvas');
      const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
      let count = 0;
      for (let i = 0; i < d.length; i += 4) if (d[i] || d[i + 1] || d[i + 2]) count++;
      return count;
    });
    assert.ok(nonBlack > 10000, 'Expected Tab 4 canvas to render AMP Watch pixels');

    await page.locator('#sim-btn-a').click();
    assert.match(await page.locator('#sim-status').textContent(), /PLAYLIST/);
    await page.locator('#sim-btn-a').click();
    assert.match(await page.locator('#sim-status').textContent(), /SYSTEM/);
    await page.locator('#sim-btn-a').click();
    assert.match(await page.locator('#sim-status').textContent(), /RADIO/);
    await page.locator('#sim-btn-play').click();
    assert.match(await page.locator('#sim-status').textContent(), /STOP/);
    await page.locator('#sim-btn-aod').click();
    assert.match(await page.locator('#sim-status').textContent(), /AOD/);
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
});
