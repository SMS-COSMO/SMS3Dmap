const automator = require('miniprogram-automator');
const fs = require('fs');
const path = require('path');

(async () => {
  let mp;
  try {
    mp = await automator.connect({ wsEndpoint: 'ws://127.0.0.1:9420' });
  } catch (e) {
    console.log('CONNECT_FAIL ' + (e && e.message));
    process.exit(2);
  }
  console.log('CONNECTED');
  const logs = [];
  mp.on('console', (m) => {
    try {
      const args = (m.args || []).map(a => (a && a.value !== undefined) ? a.value : '').join(' ');
      logs.push('[' + m.type + '] ' + args);
    } catch (e) {}
  });
  mp.on('exception', (e) => logs.push('[exception] ' + JSON.stringify(e).slice(0, 400)));
  await new Promise(r => setTimeout(r, 15000));
  console.log('=== LOGS ===');
  console.log(logs.slice(-80).join('\n'));
  try {
    const shot = await mp.screenshot({});
    fs.writeFileSync(path.join(__dirname, 'shot-ide.png'), Buffer.from(shot, 'base64'));
    console.log('SCREENSHOT_OK');
  } catch (e) { console.log('SCREENSHOT_FAIL ' + (e && e.message)); }
  try { mp.disconnect(); } catch (e) {}
  process.exit(0);
})().catch(e => { console.error('FAIL ' + (e && e.stack || e)); process.exit(1); });
