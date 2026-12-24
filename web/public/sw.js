// Offline support: pages come from the network first, hashed assets from the cache first.
const CACHE = "pre-v1";
self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (e) => e.waitUntil(self.clients.claim()));
self.addEventListener("fetch", (event) => {
  const { request } = event;
  if (request.method !== "GET" || new URL(request.url).origin !== location.origin) return;
  const store = async () => {
    const response = await fetch(request);
    if (response.ok) (await caches.open(CACHE)).put(request, response.clone());
    return response;
  };
  const hashed = request.url.includes("/assets/");
  event.respondWith(
    hashed
      ? caches.match(request).then((hit) => hit ?? store())
      : store().catch(async () => (await caches.match(request)) ?? Response.error()),
  );
});
