// Local validation launcher: keeps stdin pipe alive for the HoneyGUI letter shell.
import net from 'node:net';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '..');
const cwd = path.join(root, 'build');
const exe = path.join(cwd, 'gui.exe');
const portFile = path.join(cwd, 'hd_inspect.port');
try { fs.rmSync(portFile, { force: true }); } catch {}
const port = await new Promise((resolve, reject) => {
  const s = net.createServer();
  s.once('error', reject);
  s.listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => resolve(p)); });
});
const out = fs.openSync(path.join(cwd, 'sim.log'), 'w');
const child = spawn(exe, [], { cwd, detached: false, windowsHide: false,
  stdio: ['pipe', 'pipe', 'pipe'],
  env: { ...process.env, HONEYGUI_INSPECT_PORT: String(port), SDL_STDIO_REDIRECT: '0' } });
child.stdout.on('data', d => fs.writeSync(out, d));
child.stderr.on('data', d => fs.writeSync(out, d));
child.stdin.on('error', () => {});
console.log(JSON.stringify({ pid: child.pid, port, root }));
const stop = () => { try { child.kill(); } catch {} process.exit(0); };
process.on('SIGTERM', stop); process.on('SIGINT', stop);
setInterval(() => {}, 60000);
