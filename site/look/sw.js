const NAME = 'smk420-manual-%BUILD%', FILES = %FILES%, OURS = /^smk(37|420)-/;
self.addEventListener('install', event => event.waitUntil(caches.open(NAME).then(cache => cache.addAll(FILES.map(f => new Request(f, { cache: 'reload' })))).then(() => self.skipWaiting())));
self.addEventListener('activate', event => event.waitUntil((async () => {
  const old = (await caches.keys()).filter(n => OURS.test(n) && n !== NAME), silent = old.some(n => !n.startsWith('smk420-manual-'));
  await Promise.all(old.map(n => caches.delete(n)));
  await self.clients.claim();
  if (silent) for (const page of await self.clients.matchAll({ type: 'window' })) page.navigate(page.url).catch(() => {});
})()));
self.addEventListener('fetch', event => {
  const url = new URL(event.request.url);
  if (event.request.method !== 'GET' || url.origin !== location.origin || url.pathname.endsWith('.mp3') || /\/(firmware|lib|films)\/|\/install\.(html|js)$/.test(url.pathname)) return;
  event.respondWith(caches.open(NAME).then(async cache => {
    const kept = await cache.match(event.request, { ignoreSearch: true });
    if (kept) return kept;
    const fresh = await fetch(event.request);
    if (fresh.ok && fresh.status === 200) cache.put(event.request, fresh.clone());
    return fresh;
  }));
});
