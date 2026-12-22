const automator = require('miniprogram-automator');
(async () => {
  const mp = await automator.connect({ wsEndpoint: 'ws://127.0.0.1:9422' });
  console.log('CONNECTED');
  try { const r = await mp.evaluate(() => 2 + 2); console.log('EVAL', r); }
  catch (e) { console.log('EVAL_FAIL', (e && e.message || '').slice(0,120)); }
  process.exit(0);
})().catch(e => { console.log('CONN_FAIL', (e && e.message||'').slice(0,150)); process.exit(1); });
