Module.preRun = Module.preRun || [];
Module.preRun.push(function () {
  addRunDependency('sms3d-indexeddb');
  let syncing = false;
  let pending = false;
  const finish = () => {
    try { FS.syncfs(false, () => removeRunDependency('sms3d-indexeddb')); }
    catch (_) { removeRunDependency('sms3d-indexeddb'); }
  };
  try {
    FS.mkdirTree('/sms3d-data');
    FS.mount(IDBFS, {}, '/sms3d-data');
    Module.persistenceAvailable = true;
    FS.syncfs(true, error => {
      if (error) console.warn('无法读取浏览器存档，将使用临时存档', error);
      finish();
    });
  } catch (error) {
    console.warn('IndexedDB 不可用，将使用临时存档', error);
    Module.persistenceAvailable = false;
    try { FS.mkdirTree('/sms3d-data'); } catch (_) {}
    finish();
  }
  function runPersist() {
    if (!Module.persistenceAvailable || syncing) return;
    syncing = true;
    const done = () => {
      syncing = false;
      if (pending) { pending = false; runPersist(); }
    };
    try { FS.syncfs(false, done); }
    catch (_) { done(); }
  }
  Module.webPersist = function () {
    if (!Module.persistenceAvailable) return;
    if (syncing) { pending = true; return; }
    runPersist();
  };
});
