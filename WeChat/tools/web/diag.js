const puppeteer = require('puppeteer-core');
const EDGE = 'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe';
(async () => {
  const browser = await puppeteer.launch({ executablePath: EDGE, headless: 'new',
    args: ['--no-sandbox','--disable-gpu','--enable-unsafe-swiftshader','--use-angle=swiftshader'],
    defaultViewport: { width: 640, height: 360 } });
  const page = await browser.newPage();
  page.on('console', m => console.log('CONSOLE', m.type(), m.text().slice(0,200)));
  page.on('pageerror', e => console.log('PAGEERROR', e.message));
  page.on('requestfailed', r => console.log('REQFAIL', r.url().slice(0,120), r.failure() && r.failure().errorText));
  page.on('response', r => { if (r.status() >= 400 && r.url().indexOf('Failed') < 0) console.log('HTTP', r.status(), r.url().slice(0,120)); });
  await page.goto('http://127.0.0.1:8770/tools/web/index.html', { waitUntil: 'load', timeout: 30000 });
  console.log('TITLE', await page.title());
  const info = await page.evaluate(() => ({
    scripts: Array.from(document.scripts).map(s => s.src),
    hasHarness: typeof window.Module,
    body: document.body.innerHTML.slice(0, 200),
  }));
  console.log('INFO', JSON.stringify(info));
  await new Promise(r => setTimeout(r, 6000));
  await browser.close();
  process.exit(0);
})().catch(e => { console.error('FAIL', e && e.message); process.exit(1); });
