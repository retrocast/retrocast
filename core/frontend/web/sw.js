/* Adds the two headers a browser wants before it lets a page use threads, for a server that does not send them (GitHub
 * Pages): to the page and its threads' script. Everything else goes past it (play.js, threads()). */
'use strict';
addEventListener('install', () => skipWaiting());
addEventListener('activate', e => e.waitUntil(clients.claim()));
addEventListener('fetch', e => {
  if (e.request.mode !== 'navigate' && e.request.destination !== 'worker') return;
  e.respondWith(fetch(e.request).then(r => {
    if (r.type === 'opaqueredirect') return r;
    const headers = new Headers(r.headers);
    headers.set('Cross-Origin-Opener-Policy', 'same-origin');
    headers.set('Cross-Origin-Embedder-Policy', 'require-corp');
    return new Response(r.body, {status: r.status, statusText: r.statusText, headers});
  }));
});
