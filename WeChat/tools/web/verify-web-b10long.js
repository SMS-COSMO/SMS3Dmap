const puppeteer = require('puppeteer-core');
const fs = require('fs');

const EDGE = 'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe';

(async () => {
  const browser = await puppeteer.launch({
    executablePath: EDGE,
    headless: 'new',
    args: ['--no-sandbox', '--disable-gpu', '--enable-unsafe-swiftshader', '--use-angle=swiftshader', '--window-size=1280,720'],
    defaultViewport: { width: 1280, height: 720 },
  });
  const page = await browser.newPage();
  page.on('console', (msg) => {
    const t = msg.text();
    if (t.indexOf('[ProtocolLaunch]') >= 0) return;
    console.log('[' + msg.type() + '] ' + t.slice(0, 400));
  });
  page.on('pageerror', (e) => console.log('[pageerror] ' + (e && e.message)));
  await page.goto('http://127.0.0.1:8770/tools/web/index.html', { waitUntil: 'load', timeout: 30000 });
  await new Promise(r => setTimeout(r, 60000));
  try {
    await page.screenshot({ path: 'C:\\project\\WeChatProjects\\SMS3Dmap\\tools\\web\\shot_b10_60s.png' });
    console.log('[verify] screenshot saved');
  } catch (e) { console.log('[verify] screenshot failed ' + e.message); }
  await browser.close();
  process.exit(0);
})().catch(e => { console.error('VERIFY_FAIL ' + (e && e.stack || e)); process.exit(1); });
