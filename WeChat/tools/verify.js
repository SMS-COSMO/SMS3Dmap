const automator = require('miniprogram-automator');
const fs = require('fs');

const CLI = 'D:\\app\\Tencent\\微信web开发者工具\\cli.bat';
const PROJECT = 'C:\\project\\WeChatProjects\\SMS3Dmap';

(async () => {
  const mp = await automator.launch({ cliPath: CLI, projectPath: PROJECT, timeout: 180000 });
  console.log('LAUNCHED');
  const logs = [];
  mp.on('console', (msg) => {
    const args = (msg.args || []).map(a => (a && a.value !== undefined) ? a.value : JSON.stringify(a)).join(' ');
    logs.push('[' + msg.type + '] ' + args);
  });
  mp.on('exception', (e) => logs.push('[exception] ' + JSON.stringify(e)));
  await new Promise(r => setTimeout(r, 20000));
  console.log('=== LOGS (last 60) ===');
  console.log(logs.slice(-60).join('\n'));
  try {
    const shot = await mp.screenshot({});
    fs.writeFileSync(PROJECT + '\\tools\\shot.png', Buffer.from(shot, 'base64'));
    console.log('SCREENSHOT_OK');
  } catch (e) { console.log('SCREENSHOT_FAIL ' + (e && e.message)); }
  try { await mp.close(); } catch (e) {}
  process.exit(0);
})().catch(e => { console.error('VERIFY_FAIL ' + (e && e.stack || e)); process.exit(1); });
