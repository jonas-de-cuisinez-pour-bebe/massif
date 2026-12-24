// Petit serveur pour essayer Massif sur sa machine : node Web/outils/sert.mjs [port]
import { createServer } from 'node:http';
import { createReadStream, statSync } from 'node:fs';
import { extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';
const RACINE = fileURLToPath(new URL('..', import.meta.url)), PORT = +(process.argv[2] || process.env.PORT || 8791);
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.avif': 'image/avif', '.png': 'image/png', '.svg': 'image/svg+xml', '.json': 'application/json', '.woff2': 'font/woff2', '.ttf': 'font/ttf', '.webmanifest': 'application/manifest+json' };
createServer((q, r) => {
  try {
    let f = normalize(decodeURIComponent(new URL(q.url, 'http://a').pathname)).replace(/^([/\\]|\.\.)+/, '');
    if (!f || f.endsWith('/')) f += 'index.html';
    const p = join(RACINE, f), s = statSync(p);
    if (!s.isFile()) throw 0;
    const e = `"${s.size}-${s.mtimeMs}"`;
    if (q.headers['if-none-match'] === e) { r.writeHead(304); return r.end(); }
    r.writeHead(200, { 'content-type': TYPES[extname(p)] || 'application/octet-stream', 'content-length': s.size, 'cache-control': 'no-cache', etag: e });
    createReadStream(p).on('error', () => r.destroy()).pipe(r);
  } catch { r.writeHead(404); r.end('rien ici'); }
}).on('error', e => {
  console.log(e.code === 'EADDRINUSE' ? `Le port ${PORT} est déjà pris : le jeu tourne peut-être déjà, ouvre http://localhost:${PORT}/. Sinon, choisis-en un autre : node Web/outils/sert.mjs ${PORT + 1}` : e.message); process.exit(1);
}).listen(PORT, '127.0.0.1', () => console.log(`Massif : http://localhost:${PORT}/`));
