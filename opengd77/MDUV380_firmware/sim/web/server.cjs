// Local web front panel for the unmodified MD-UV390 Plus firmware.
const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { randomUUID } = require('node:crypto');
const { spawn } = require('node:child_process');

const sim = path.resolve(__dirname, '..');
const site = path.resolve(sim, '../../../..', 'Web-CPS-Tasarim.html');
const port = Number(process.env.SIM_WEB_PORT || 8776);
const hosts = new Set(['127.0.0.1:' + port, 'localhost:' + port, process.env.SIM_WEB_HOST].filter(Boolean));
const portable = path.join(os.homedir(), 'sim_tools', 'renode_unzip', 'renode_1.17.1-portable', 'renode.exe');
const renode = process.env.SIM_RENODE || (fs.existsSync(portable) ? portable : 'renode');
const keys = new Set(['GREEN','RED','UP','DOWN','SK1','SK2','STAR','HASH','PTT','CW','CCW', ...'0123456789']);
const sessions = new Map();
const idleLimit = 20 * 60 * 1000;
const pathArg = filename => '"' + filename.replaceAll('\\', '/') + '"';
const monitorFile = filename => '@' + filename.replaceAll('\\', '/').replaceAll(' ', '\\ ');
const run = seconds => 'emulation RunFor "' + seconds + '"';
const tap = key => ['keys Press "' + key + '"', run(0.35), 'keys ReleaseAll', run(0.35)];

class Radio {
  constructor() {
    this.id = randomUUID();
    this.dir = fs.mkdtempSync(path.join(os.tmpdir(), 'ta8bmo-radio-'));
    this.lastSeen = Date.now();
    this.version = 0;
    this.sequence = 0;
    this.phase = 'boot';
    this.rotaryB = false;
    this.ptt = false;
    this.child = spawn(renode, ['--console', '--disable-gui', '--plain', '--config', path.join(this.dir, 'renode.config')], {
      cwd: sim, windowsHide: true, stdio: ['pipe','pipe','pipe']
    });
    this.child.stdin.on('error', error => this.fail(error.message));
    this.child.on('error', error => this.fail(error.message));
    this.child.stdout.on('data', data => this.output(data));
    this.child.stderr.on('data', data => this.output(data));
    this.child.on('exit', () => {
      if (!this.closed && !this.error) this.fail('Renode kapandı.');
      this.clean();
    });
    this.boot();
  }
  boot() {
    const elf = process.env.SIM_ELF || path.resolve(sim, '../MDUV380_10W_PLUS_FW/MDUV380_firmware.elf');
    const commands = ['$elf=' + monitorFile(elf), 'include @renode/boot.resc',
      'spi1.spiflash LoadImage ' + pathArg(path.join(__dirname, 'demo.bin')),
      run(5), ...tap('GREEN'), ...tap('GREEN')];
    this.execute(commands, 'boot');
  }
  execute(commands, phase) {
    this.phase = phase;
    this.log = '';
    this.marker = 'WEB_DONE_' + (++this.sequence);
    const script = path.join(this.dir, 'input.resc');
    try {
      fs.writeFileSync(script, [...commands, 'lcd SaveScreen ' + pathArg(path.join(this.dir, 'lcd.png')),
        'lcd Tag "' + this.marker + '"'].join('\n') + '\n');
      this.timer = setTimeout(() => this.fail('Firmware yanıt vermedi.'), phase === 'boot' ? 240000 : 90000);
      this.child.stdin.write('include ' + monitorFile(script) + '\n');
    } catch (error) { this.fail(error.message); }
  }
  output(data) {
    if (this.closed || this.error) return;
    this.log = ((this.log || '') + data.toString()).slice(-10000);
    if (/There was an error|Unhandled exception|Could not find (?:file|command)|Error E[0-9]+:/i.test(this.log)) {
      return this.fail(this.log.slice(-1400));
    }
    if (!this.marker || !this.log.includes('@@ ' + this.marker)) return;
    clearTimeout(this.timer);
    this.marker = null;
    try {
      const image = fs.readFileSync(path.join(this.dir, 'lcd.png'));
      if (!this.image || !image.equals(this.image)) {
        this.image = image;
        this.version++;
      }
      this.phase = 'ready';
      if (this.pending) {
        const action = this.pending;
        this.pending = null;
        this.action(action);
      }
    } catch (error) { this.fail(error.message); }
  }
  action({ key, modifier, long }) {
    const steps = [];
    if (modifier) steps.push('keys Press "' + modifier + '"', run(0.2));
    if (key === 'PTT') {
      this.ptt = !this.ptt;
      steps.push('keys ' + (this.ptt ? 'Press' : 'Release') + ' "PTT"', run(0.35));
    } else if (key === 'CW' || key === 'CCW') {
      this.rotaryB = !this.rotaryB;
      const a = key === 'CW' ? !this.rotaryB : this.rotaryB;
      steps.push('gpioPortE OnGPIO 14 ' + a, 'gpioPortB OnGPIO 11 ' + this.rotaryB, run(0.25));
    } else {
      steps.push('keys Press "' + key + '"', run(long ? 1.6 : 0.35), 'keys Release "' + key + '"', run(0.35));
    }
    if (modifier) steps.push('keys Release "' + modifier + '"', run(0.2));
    this.execute(steps, 'key');
  }
  fail(reason) {
    if (this.error || this.closed) return;
    console.error('Sanal telsiz:', reason);
    this.error = true;
    this.phase = 'error';
    clearTimeout(this.timer);
    this.child.kill();
    if (!this.child.pid) this.clean();
  }
  close() {
    this.closed = true;
    clearTimeout(this.timer);
    this.child.kill();
    if (this.child.exitCode !== null || !this.child.pid) this.clean();
  }
  clean() {
    fs.rm(this.dir, { recursive: true, force: true, maxRetries: 3 }, error => {
      if (error) console.error('Oturum klasörü temizlenemedi:', error.message);
    });
  }
}

let warm;
function newSession() {
  const radio = warm && !warm.error ? warm : new Radio();
  if (warm && warm !== radio) warm.close();
  warm = null;
  radio.lastSeen = Date.now();
  sessions.set(radio.id, radio);
  return radio;
}
function end(id) {
  sessions.get(id)?.close();
  sessions.delete(id);
}
const server = http.createServer((req, res) => {
  function send(code, body, type = 'application/json') {
    res.writeHead(code, { 'Content-Type': type, 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' });
    res.end(type === 'application/json' ? JSON.stringify(body) : body);
  }
  if (!hosts.has(req.headers.host)) return send(403, {});
  let url;
  try { url = new URL(req.url, 'http://localhost'); } catch { return send(400, {}); }
  const { pathname, searchParams } = url;
  if (req.method === 'GET' && pathname === '/api/health') return send(200, { service: 'ta8bmo-radio' });
  if (req.method === 'GET' && ['/', '/Web-CPS-Tasarim.html', '/radio.js'].includes(pathname)) {
    const js = pathname === '/radio.js';
    try { send(200, fs.readFileSync(js ? path.join(__dirname, 'radio.js') : site), js ? 'text/javascript; charset=utf-8' : 'text/html; charset=utf-8'); }
    catch { send(500, { error: 'Panel yüklenemedi.' }); }
    return;
  }
  // Mutations require a same-origin browser request. File previews navigate to the hosted panel first.
  const origin = req.headers.origin;
  if (req.method === 'POST' && (req.headers['x-radio-panel'] !== '1' || (origin && !['https://' + req.headers.host, 'http://' + req.headers.host].includes(origin)))) {
    return send(403, {});
  }
  if (pathname === '/api/radio' && req.method === 'POST') {
    if (sessions.size >= 4) return send(429, { error: 'Tüm sanal telsizler kullanımda. Biraz sonra tekrar dene.' });
    return send(201, { id: newSession().id });
  }
  const match = /^\/api\/radio\/([\da-f-]{36})\/(state|screen|key|end)$/.exec(pathname);
  const radio = match && sessions.get(match[1]);
  if (!radio) return send(404, {});
  const op = match[2];
  radio.lastSeen = Date.now();
  if (op === 'state' && req.method === 'GET') return send(200, { phase: radio.pending ? 'key' : radio.phase, version: radio.version, ptt: radio.ptt });
  if (op === 'screen' && req.method === 'GET' && radio.image) return send(200, radio.image, 'image/png');
  if (op === 'end' && req.method === 'POST') { end(radio.id); return send(200, {}); }
  if (op === 'key' && req.method === 'POST') {
    const key = searchParams.get('key');
    const modifier = searchParams.get('modifier');
    if (!keys.has(key) || (modifier && !['SK1','SK2'].includes(modifier))) return send(400, {});
    if (!['ready','tick'].includes(radio.phase) || radio.pending) return send(409, {});
    const action = { key, modifier, long: searchParams.get('long') === '1' };
    if (radio.phase === 'tick') radio.pending = action;
    else radio.action(action);
    return send(202, {});
  }
  send(404, {});
});

setInterval(() => {
  for (const [id, radio] of sessions) {
    const idle = Date.now() - radio.lastSeen;
    if (idle > idleLimit) end(id);
    else if (idle < 3500 && radio.phase === 'ready') radio.execute([run(0.2)], 'tick');
  }
}, 3000).unref();
function openPanel() {
  if (process.argv.includes('--open') && process.platform === 'win32') {
    const browser = spawn('explorer.exe', ['http://127.0.0.1:' + port + '/#telsiz'], { windowsHide: true, stdio: 'ignore' });
    browser.on('error', () => console.error('Paneli tarayıcıda aç: http://127.0.0.1:' + port + '/'));
    browser.unref();
  }
}
server.on('error', async error => {
  if (error.code === 'EADDRINUSE' && process.argv.includes('--open')) {
    try {
      const response = await fetch('http://127.0.0.1:' + port + '/api/health', { signal: AbortSignal.timeout(1500) });
      if ((await response.json()).service === 'ta8bmo-radio') {
        openPanel();
        return;
      }
    } catch { /* Report the original bind error below. */ }
  }
  console.error(error.message);
  process.exitCode = 1;
});
server.listen(port, '127.0.0.1', () => {
  console.log('Sanal telsiz http://127.0.0.1:' + port + '/');
  warm = new Radio();
  openPanel();
});
function shutdown() {
  warm?.close();
  for (const id of sessions.keys()) end(id);
  server.close();
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
