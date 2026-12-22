const automator = require('miniprogram-automator');
(async () => {
  const mp = await automator.connect({ wsEndpoint: 'ws://127.0.0.1:9420' });
  console.log('CONNECTED');
  const tryCall = async (name, fn) => {
    try { const r = await fn(); console.log(name, 'OK', JSON.stringify(r).slice(0, 300)); }
    catch (e) { console.log(name, 'FAIL', (e && e.message || '').slice(0, 200)); }
  };
  await tryCall('evaluate', () => mp.evaluate(() => 1 + 1));
  await tryCall('systemInfo', () => mp.systemInfo());
  await tryCall('screenshot', () => mp.screenshot({}));
  process.exit(0);
})().catch(e => { console.error('FAIL', e && e.message); process.exit(1); });
