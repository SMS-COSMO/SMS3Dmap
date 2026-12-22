// SMS3Dmap 网页版 Service Worker
// 每次发布新版本时请递增 CACHE_NAME，使旧缓存被清理。
// 注意：index.html 会给 dist 资源 URL 加 ?v=<版本哈希>；这里按完整 URL 缓存，
// 旧版本的 dist 条目不会命中新版本 URL，避免只更新 wasm 时被旧缓存挡住。
const CACHE_NAME = 'sms3d-web-v1';
const CORE_ASSETS = ['./', './index.html'];

self.addEventListener('install', event => {
  event.waitUntil(
    caches.open(CACHE_NAME)
      .then(cache => cache.addAll(CORE_ASSETS))
      .catch(() => undefined)
      .then(() => self.skipWaiting())
  );
});

self.addEventListener('activate', event => {
  event.waitUntil(
    caches.keys()
      .then(keys => Promise.all(keys.filter(key => key !== CACHE_NAME).map(key => caches.delete(key))))
      .then(() => self.clients.claim())
  );
});

self.addEventListener('fetch', event => {
  const request = event.request;
  if (request.method !== 'GET') return;
  const url = new URL(request.url);
  if (url.origin !== location.origin) return;

  // 页面导航优先网络，确保 index.html 更新能立即生效；离线时回退到缓存。
  if (request.mode === 'navigate') {
    event.respondWith(
      fetch(request, {cache: 'no-store'})
        .then(response => {
          if (response && response.ok) {
            const copy = response.clone();
            caches.open(CACHE_NAME).then(cache => cache.put('./index.html', copy)).catch(() => undefined);
          }
          return response;
        })
        .catch(async () => {
          return (await caches.match('./index.html', { ignoreVary: true }))
            || (await caches.match('./', { ignoreVary: true }))
            || Response.error();
        })
    );
    return;
  }

  // dist 下的 wasm/js/data 走 cache-first，首次加载后不再重复下载。
  if (!url.pathname.includes('/dist/')) return;
  event.respondWith(
    caches.match(request, { ignoreVary: true }).then(hit => {
      if (hit) return hit;
      return fetch(request).then(response => {
        if (response && response.ok) {
          const copy = response.clone();
          caches.open(CACHE_NAME).then(cache => cache.put(request, copy)).catch(() => undefined);
        }
        return response;
      });
    })
  );
});
