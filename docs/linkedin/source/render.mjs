// render.mjs - runs an HTML page in headless Microsoft Edge and saves what it produces.
// Needs only Node.js (18+) and Edge; nothing to install.
//
//   node render.mjs video.html ../MonitorEveryPart_LinkedIn_Video.mp4
//   node render.mjs "video.html?stills=3,20,35" stills.png
//
// The page must define window.recordVideo(), an async function that leaves its
// result in window.__resultBytes and offers window.__resultChunk(pos, len) -> base64.
// Edge is controlled over a private pipe (--remote-debugging-pipe): no network port is opened.
import { spawn } from 'node:child_process';
import { writeFileSync, mkdirSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
import { resolve, join } from 'node:path';
import { tmpdir } from 'node:os';

const [, , pageArg, outPath, timeoutArg] = process.argv;
if (!pageArg || !outPath) {
  console.error('usage: node render.mjs <page.html[?query]> <output-file> [timeoutSeconds]');
  process.exit(1);
}
const timeoutMs = (Number(timeoutArg) || 900) * 1000;
const EDGE = 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe';
// a fresh browser profile per run, so a leftover Edge can never block this one
const profile = join(tmpdir(), 'monitoreverypart-render-' + process.pid);
mkdirSync(profile, { recursive: true });

const [pageFile, query] = pageArg.split('?');
const pageUrl = pathToFileURL(resolve(pageFile)).href + (query ? '?' + query : '');

const edge = spawn(EDGE, [
  '--headless=new', '--remote-debugging-pipe', `--user-data-dir=${profile}`,
  '--allow-file-access-from-files',          // lets the page read its own image files
  '--disable-background-timer-throttling', '--disable-renderer-backgrounding',
  '--no-first-run', '--no-default-browser-check', '--mute-audio', 'about:blank',
], { stdio: ['ignore', 'ignore', 'ignore', 'pipe', 'pipe'] });

let finished = false;
edge.on('exit', (code) => {               // Edge closed before we were done: stop instead of waiting
  if (!finished) { console.error('Edge stopped unexpectedly (exit code ' + code + ')'); process.exit(3); }
});
const toEdge = edge.stdio[3];
const fromEdge = edge.stdio[4];
let nextId = 1;
const waiting = new Map();
let pending = Buffer.alloc(0);

fromEdge.on('data', (chunk) => {
  pending = Buffer.concat([pending, chunk]);
  let end;
  while ((end = pending.indexOf(0)) !== -1) {          // every message ends with a NUL byte
    const msg = JSON.parse(pending.subarray(0, end).toString('utf8'));
    pending = pending.subarray(end + 1);
    if (msg.id && waiting.has(msg.id)) {
      const { ok, fail } = waiting.get(msg.id);
      waiting.delete(msg.id);
      msg.error ? fail(new Error(JSON.stringify(msg.error))) : ok(msg.result);
    }
  }
});

function send(method, params = {}, sessionId) {
  const id = nextId++;
  const msg = { id, method, params };
  if (sessionId) msg.sessionId = sessionId;
  toEdge.write(JSON.stringify(msg) + '\0');
  return new Promise((ok, fail) => waiting.set(id, { ok, fail }));
}

async function evaluate(sessionId, expression, awaitPromise = false) {
  const r = await send('Runtime.evaluate', { expression, awaitPromise, returnByValue: true }, sessionId);
  if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description || JSON.stringify(r.exceptionDetails));
  return r.result.value;
}

const killer = setTimeout(() => { console.error('timeout'); edge.kill(); process.exit(2); }, timeoutMs);
try {
  const { targetId } = await send('Target.createTarget', { url: 'about:blank' });
  const { sessionId } = await send('Target.attachToTarget', { targetId, flatten: true });
  await send('Page.enable', {}, sessionId);
  await send('Page.navigate', { url: pageUrl }, sessionId);
  for (let i = 0; i < 100; i++) {
    if (await evaluate(sessionId, 'typeof window.recordVideo === "function"')) break;
    await new Promise((r) => setTimeout(r, 200));
  }
  const started = Date.now();
  const info = await evaluate(sessionId, 'window.recordVideo()', true);
  console.log('done in', ((Date.now() - started) / 1000).toFixed(1), 's:', JSON.stringify(info));
  const size = await evaluate(sessionId, 'window.__resultBytes.length');
  const parts = [];
  for (let pos = 0; pos < size; pos += 3_000_000) {
    parts.push(Buffer.from(await evaluate(sessionId, `window.__resultChunk(${pos}, 3000000)`), 'base64'));
  }
  writeFileSync(outPath, Buffer.concat(parts));
  console.log('saved', outPath, size, 'bytes');
} catch (err) {
  console.error('failed:', err.message);
  process.exitCode = 1;
} finally {
  finished = true;
  clearTimeout(killer);
  try { await send('Browser.close'); } catch { edge.kill(); }
  setTimeout(() => process.exit(), 500);
}
