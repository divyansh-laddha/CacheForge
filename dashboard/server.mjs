// Optional loopback-only bridge. Offline reports work without Node.
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { resolve } from 'node:path';

const run = promisify(execFile);
const binary = resolve(process.argv[2] || (process.platform === 'win32' ? 'cacheforge.exe' : 'build/cacheforge'));
const port = 4173;
const host = '127.0.0.1:' + port;
const files = { '/': 'index.html', '/app.js': 'app.js', '/sample.js': 'sample.js', '/twitter.js': 'twitter.js', '/style.css': 'style.css' };
let busy = false;
createServer(async (req, res) => {
  function send(code, body, type = 'text/plain') {
    res.writeHead(code, { 'Content-Type': type + '; charset=utf-8', 'Cache-Control': 'no-store',
      'X-Content-Type-Options': 'nosniff', 'Content-Security-Policy': "default-src 'self'; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'" });
    res.end(body);
  }
  if (req.headers.host !== host) return send(403, 'Invalid host');
  if (req.method === 'GET' && Object.hasOwn(files, req.url)) {
    const file = files[req.url];
    try {
      return send(200, await readFile(new URL(file, import.meta.url)),
        file.endsWith('.js') ? 'text/javascript' : file.endsWith('.css') ? 'text/css' : 'text/html');
    } catch { return send(404, 'Missing file'); }
  }
  if (req.method !== 'POST' || req.url !== '/bench') return send(404, 'Unknown route');
  if (req.headers.origin !== 'http://' + host || req.headers['content-type'] !== 'application/json')
    return send(403, 'Use the local dashboard');
  if (busy) return send(409, 'A benchmark is already running.');
  busy = true;
  try {
    let text = '';
    for await (const chunk of req) {
      text += chunk;
      if (text.length > 256) return send(413, 'Invalid request');
    }
    const { count, seed } = JSON.parse(text);
    if (![10000,50000,100000,250000].includes(count) || !Number.isInteger(seed) || seed < 0 || seed > 4294967295)
      return send(400, 'Choose a valid request count and seed.');
    const { stdout } = await run(binary, ['bench','--requests',String(count),'--seed',String(seed)],
      { windowsHide: true, timeout: 120000 });
    send(200, stdout, 'text/csv');
  } catch { send(500, 'Run failed. Check that CacheForge is built and try a smaller trace.'); }
  finally { busy = false; }
}).listen(port, '127.0.0.1', () => console.log('CacheForge running at http://' + host + '/  (Ctrl+C to stop)'));
