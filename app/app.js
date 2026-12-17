/* Espectrofotómetro de barrido: app web (PWA) que habla con el ESP32 por MQTT sobre WebSocket seguro.
 * Tópicos: <base>/cmd (comandos), <base>/resp (líneas de la Nucleo), <base>/estado (online/offline).
 * El protocolo de la Nucleo: "OK ...", "ERR ...", "D,<lambda>,<S>,<R>". */
'use strict';

const $ = (id) => document.getElementById(id);
const LS_CFG = 'espectro.cfg', LS_SES = 'espectro.sesion';

/* ------------------------------------------------------------------ estado de la sesión */
const ses = loadSession();
function newSession() {
  return { dark: null, blank: null, lambda: null, homed: false,
           names: ['Blanco', 'P1', 'P2', 'P3', 'M1', 'M2'], marks: [false, true, true, true, true, true],
           A: [null, null, null, null, null, null], hist: [], scanBlank: null, scanSample: null };
}
function loadSession() {
  try { return Object.assign(newSession(), JSON.parse(localStorage.getItem(LS_SES)) || {}); }
  catch { return newSession(); }
}
function saveSession() { localStorage.setItem(LS_SES, JSON.stringify(ses)); }

/* ------------------------------------------------------------------ transporte: MQTT o demo */
let link = null;              // { send(cmd), close() }
const lineWaiters = new Set();
let equipoOnline = false;

function onLine(line) {
  log(line, line.startsWith('ERR') ? 'err' : line.startsWith('>') ? 'cmd' : '');
  for (const w of [...lineWaiters]) w(line);
}

function setBadge(id, on, text) { const b = $(id); b.classList.toggle('on', on); if (text) b.textContent = text; }

/* Cliente MQTT 3.1.1 mínimo sobre WebSocket (QoS 0), para el broker del ESP32. Sin librerías. */
class MiniMqtt {
  constructor(url, { username, password, clientId, keepalive = 20 }) {
    Object.assign(this, { url, username, password, clientId, keepalive });
    this.onconnect = this.onmessage = this.onclose = this.onerror = () => {};
    this.closing = false; this.buf = new Uint8Array(0); this.pid = 1;
    this.enc = new TextEncoder(); this.dec = new TextDecoder();
    this.open();
  }
  open() {
    let ws;
    try { ws = new WebSocket(this.url, ['mqtt']); } catch (e) { this.onerror(e.message); return; }
    this.ws = ws; ws.binaryType = 'arraybuffer'; this.buf = new Uint8Array(0);
    ws.onopen = () => {
      const s = (x) => this.str(x);
      const flags = 0x02 | (this.username ? 0x80 : 0) | (this.password ? 0x40 : 0);
      const vh = [...s('MQTT'), 4, flags, this.keepalive >> 8, this.keepalive & 255];
      const pl = [...s(this.clientId), ...(this.username ? s(this.username) : []), ...(this.password ? s(this.password) : [])];
      this.packet(0x10, [...vh, ...pl]);
    };
    ws.onmessage = (ev) => { this.feed(new Uint8Array(ev.data)); };
    ws.onerror = () => this.onerror('no se pudo abrir ' + this.url);
    ws.onclose = () => {
      clearInterval(this.ping); this.onclose();
      if (!this.closing) this.retry = setTimeout(() => this.open(), 3000);
    };
  }
  str(x) { const b = this.enc.encode(x); return [b.length >> 8, b.length & 255, ...b]; }
  packet(h, body) {
    const len = []; let n = body.length;
    do { let d = n % 128; n = Math.floor(n / 128); if (n) d |= 128; len.push(d); } while (n);
    if (this.ws && this.ws.readyState === 1) this.ws.send(new Uint8Array([h, ...len, ...body]));
  }
  feed(chunk) {
    const b = new Uint8Array(this.buf.length + chunk.length); b.set(this.buf); b.set(chunk, this.buf.length);
    let i = 0;
    for (;;) {
      if (b.length - i < 2) break;
      let len = 0, mul = 1, j = i + 1, d;
      do { if (j >= b.length) { j = -1; break; } d = b[j++]; len += (d & 127) * mul; mul *= 128; } while (d & 128);
      if (j < 0 || j + len > b.length) break;
      this.handle(b[i], b.subarray(j, j + len)); i = j + len;
    }
    this.buf = b.slice(i);
  }
  handle(h, p) {
    const type = h >> 4;
    if (type === 2) {                                   // CONNACK
      if (p[1] !== 0) { this.closing = true; this.onerror(p[1] === 4 || p[1] === 5 ? 'auth' : 'rechazado ' + p[1]); this.ws.close(); return; }
      this.ping = setInterval(() => this.packet(0xC0, []), this.keepalive * 1000 * 0.6);
      this.onconnect();
    } else if (type === 3) {                            // PUBLISH
      const tl = (p[0] << 8) | p[1], topic = this.dec.decode(p.subarray(2, 2 + tl));
      const qos = (h >> 1) & 3, start = 2 + tl + (qos ? 2 : 0);
      if (qos === 1) this.packet(0x40, [p[2 + tl], p[3 + tl]]);   // PUBACK
      this.onmessage(topic, this.dec.decode(p.subarray(start)));
    }
  }
  subscribe(topics) {
    const id = this.pid++ & 0xffff || 1;
    this.packet(0x82, [id >> 8, id & 255, ...topics.flatMap((t) => [...this.str(t), 0])]);
  }
  publish(topic, msg) { this.packet(0x30, [...this.str(topic), ...this.enc.encode(msg)]); }
  end() { this.closing = true; clearTimeout(this.retry); clearInterval(this.ping); if (this.ws) { this.packet(0xE0, []); this.ws.close(); } }
}

let beatTimer = null;
function connectMqtt(cfg) {
  const url = `ws://${cfg.host}:81/`;
  const T = { cmd: `${cfg.base}/cmd`, resp: `${cfg.base}/resp`, estado: `${cfg.base}/estado` };
  $('connMsg').textContent = 'Conectando a ' + url + '…';
  const c = new MiniMqtt(url, { username: cfg.user, password: cfg.pass, clientId: 'app-' + Math.random().toString(16).slice(2, 10) });
  c.onconnect = () => {
    setBadge('bBroker', true);
    $('connMsg').textContent = '';
    c.subscribe([T.resp, T.estado]);
    showConnected(`Conectado al broker del ESP32 (${cfg.host}) · tópico «${cfg.base}»`);
  };
  c.onmessage = (topic, s) => {
    if (topic === T.estado) {
      if (!equipoOnline) log('[equipo en línea]', 'sys');
      equipoOnline = true; setBadge('bEquipo', true);
      clearTimeout(beatTimer);
      beatTimer = setTimeout(() => { equipoOnline = false; setBadge('bEquipo', false); }, 12000);
    } else if (topic === T.resp) onLine(s);
  };
  c.onclose = () => { setBadge('bBroker', false); setBadge('bEquipo', false); equipoOnline = false; };
  c.onerror = (m) => {
    if (m === 'auth') { disconnect(); $('connMsg').textContent = 'Usuario o contraseña del broker incorrectos.'; }
    else $('connMsg').textContent = 'Sin conexión con el equipo (' + m + '). ¿Estás en su red Wi-Fi? Reintentando…';
  };
  link = { send: (cmd) => c.publish(T.cmd, cmd), close: () => c.end(), demo: false };
}

/* Simulador de la Nucleo para probar la app sin equipo. */
function connectDemo() {
  const st = { car: 0, lambda: -1, homeC: 0, homeS: 0, led: 0, scanning: false, stop: false };
  const Atrue = [0, 0.12, 0.25, 0.48, 0.31, 0.67];
  const reply = (l, ms = 60) => setTimeout(() => onLine(l), ms);
  const noise = () => Math.round((Math.random() - 0.5) * 40);
  const spec = (nm) => Math.exp(-(((nm - 560) / 120) ** 2));
  const absAt = (nm) => Atrue[st.car - 1] * (0.4 + 0.8 * Math.exp(-(((nm - 520) / 50) ** 2)));
  function counts(nm, A) {
    const R = Math.round(20000 * spec(nm) + 300 + noise());
    const S = Math.round(26000 * spec(nm) * 10 ** -A + 250 + noise());
    return [S, R];
  }
  setBadge('bEquipo', true, 'equipo (demo)'); equipoOnline = true;
  link = {
    demo: true, close() { setBadge('bEquipo', false, 'equipo'); equipoOnline = false; },
    send(cmd) {
      onLine('> ' + cmd);
      const [c, ...a] = cmd.trim().split(/\s+/); const C = c.toUpperCase();
      const nm = st.lambda > 0 ? st.lambda : 550;
      if (C === 'STOP') { st.stop = true; return; }
      if (C === 'HOME') {
        if (!a[0] || /CAR/i.test(a[0])) setTimeout(() => { st.homeC = 1; st.car = 1; onLine('OK HOME CAR'); }, 900);
        if (!a[0] || /SW/i.test(a[0])) setTimeout(() => { st.homeS = 1; st.lambda = 400; onLine('OK HOME SW'); }, 1800);
      } else if (C === 'CAR') {
        const n = +a[0]; if (!st.homeC) return reply('ERR CAR: falta HOME');
        if (!(n >= 1 && n <= 6)) return reply('ERR CAR: fuera de rango');
        setTimeout(() => { st.car = n; onLine('OK CAR'); }, 300 + 150 * Math.abs(n - st.car));
      } else if (C === 'LAMBDA') {
        if (!st.homeS) return reply('ERR LAMBDA: falta HOME');
        st.lambda = Math.round(+a[0]); reply('OK LAMBDA', 700);
      } else if (C === 'DARK') reply(`OK DARK S=${210 + noise() / 4 | 0} R=${180 + noise() / 4 | 0}`, 500);
      else if (C === 'BLANK') { st.led = 1; const [S, R] = counts(nm, 0); reply(`OK BLANK S=${S} R=${R}`, 600); }
      else if (C === 'ABS') {
        const [S, R] = counts(nm, absAt(nm));
        if (!ses.dark || !ses.blank) return reply('ERR falta DARK o BLANK');
        const A = -Math.log10(((S - ses.dark.S) / (R - ses.dark.R)) / ((ses.blank.S - ses.dark.S) / (ses.blank.R - ses.dark.R)));
        reply(`OK A=${A.toFixed(3)} S=${S} R=${R}`, 600);
      } else if (C === 'SCAN') {
        if (!st.homeS) return reply('ERR barrido sin HOME');
        const [x, y, p] = a.map(Number); st.stop = false;
        reply('OK SCAN inicio (cualquier tecla lo detiene)');
        let l = x;
        const step = () => {
          if (st.stop) return onLine('OK SCAN detenido');
          if (l > y + 0.01) return onLine('OK SCAN fin');
          const [S, R] = counts(l, st.car === 1 ? 0 : absAt(l)); st.lambda = Math.round(l);
          onLine(`D,${Math.round(l)},${S},${R}`); l += p; setTimeout(step, 120);
        };
        setTimeout(step, 300);
      } else if (C === 'STATUS') reply(`OK STATUS lambda=${st.lambda} cubeta=${st.car} led=${st.led} stream=0 homeC=${st.homeC} homeS=${st.homeS} A=--`);
      else if (C === 'ESP') reply('OK ESP ip=demo red=demo rssi=-50');
      else if (C === 'LED') { st.led = /ON/i.test(a[0]) ? 1 : 0; reply(`OK LED ${st.led ? 'ON' : 'OFF'}`); }
      else if (C === 'READ') { const [S, R] = counts(nm, 0); reply(`D,${st.lambda},${S},${R}`); reply('OK CH1 S1=3 R1=2', 120); }
      else reply('OK ' + C);
    },
  };
  showConnected('Modo demo: un simulador responde como la Nucleo. Nada sale a internet.');
}

function showConnected(text) {
  $('connForm').hidden = true; $('connInfo').hidden = false; $('connText').textContent = text;
  $('work').classList.remove('disabled');
}
function disconnect() {
  if (link) link.close();
  link = null;
  setBadge('bBroker', false); setBadge('bEquipo', false, 'equipo');
  $('connForm').hidden = false; $('connInfo').hidden = true; $('work').classList.add('disabled');
}

/* ------------------------------------------------------------------ ejecutar comandos */
let busy = false;

/* Envía un comando y junta líneas hasta que `done(line, ctx)` diga que terminó. */
function run(cmd, { timeout = 15000, done = (l) => /^(OK|ERR)\b/.test(l), onData } = {}) {
  return new Promise((resolve) => {
    if (!link) return resolve({ ok: false, lines: [], last: 'ERR sin conexión' });
    const lines = [], ctx = {};
    let timer;
    const w = (l) => {
      if (l.startsWith('>')) return;
      lines.push(l);
      if (l.startsWith('D,') && onData) onData(l);
      if (done(l, ctx)) finish(false);
    };
    const finish = (timedOut) => {
      clearTimeout(timer); lineWaiters.delete(w);
      const last = timedOut ? 'ERR sin respuesta del equipo (tiempo agotado)' : lines[lines.length - 1];
      const ok = !timedOut && !lines.some((l) => l.startsWith('ERR'));
      resolve({ ok, lines, last });
    };
    lineWaiters.add(w);
    timer = setTimeout(() => finish(true), timeout);
    link.send(cmd);
  });
}

async function task(label, fn) {
  if (busy) return;
  if (!link) return;
  busy = true; setBusy(label);
  try { await fn(); } catch (e) { log('ERR app: ' + e.message, 'err'); }
  finally { busy = false; setBusy(null); }
}
function setBusy(label) {
  $('busy').hidden = !label; if (label) $('busyText').textContent = label;
  document.querySelectorAll('#work button').forEach((b) => { if (b.id !== 'btnStop') b.disabled = !!label; });
}

const kv = (line) => Object.fromEntries([...line.matchAll(/(\w+)=([-\d.]+)/g)].map((m) => [m[1], Number(m[2])]));
function out(id, text, cls) { const o = $(id); o.textContent = text; o.className = 'out ' + (cls || ''); }
function warnOffline() { if (!equipoOnline) log('Aviso: el equipo aparece offline; el comando puede no llegar.', 'err'); }

/* ------------------------------------------------------------------ pasos */
async function stepHome() {
  warnOffline();
  out('o1', 'HOME en curso (puede tardar ~30 s)…');
  let n = 0;
  const r = await run('HOME', { timeout: 120000, done: (l) => /^(OK|ERR)\b/.test(l) && ++n === 2 });
  ses.homed = r.ok;
  out('o1', r.lines.filter((l) => /^(OK|ERR)/.test(l)).join(' · ') || r.last, r.ok ? 'ok' : 'err');
  if (r.ok) await refreshStatus();
  saveSession(); render();
}

async function refreshStatus() {
  const r = await run('STATUS', { timeout: 8000, done: (l) => /^(OK STATUS|ERR)/.test(l) });
  const s = r.lines.find((l) => l.startsWith('OK STATUS'));
  if (s) { const v = kv(s); if (v.lambda > 0) ses.lambda = v.lambda; }
  return s;
}

async function stepLambda() {
  const nm = Number($('inLambda').value);
  if (!(nm > 0)) return out('o1', 'Escribe la λ en nm.', 'err');
  out('o1', `Moviendo a ${nm} nm…`);
  const r = await run('LAMBDA ' + nm, { timeout: 60000 });
  if (r.ok) ses.lambda = nm;
  out('o1', r.ok ? `λ = ${nm} nm` : r.last, r.ok ? 'ok' : 'err');
  saveSession(); render();
}

async function stepDark() {
  warnOffline();
  out('o2', 'Midiendo oscuridad…');
  const r = await run('DARK', { timeout: 10000 });
  if (r.ok && /^OK DARK/.test(r.last)) {
    const v = kv(r.last); ses.dark = { S: v.S, R: v.R };
    out('o2', `D = ${v.S}   D_R = ${v.R}`, 'ok');
  } else out('o2', r.last, 'err');
  saveSession(); render();
}

async function goCuvette(n, outId) {
  out(outId, `Carrusel a la cubeta ${n}…`);
  const r = await run('CAR ' + n, { timeout: 30000 });
  if (!r.ok) out(outId, r.last, 'err');
  return r.ok;
}

async function stepBlank() {
  const n = Number($('inBlankCuv').value);
  if (!(await goCuvette(n, 'o3'))) return;
  out('o3', 'Midiendo blanco…');
  const r = await run('BLANK', { timeout: 10000 });
  if (r.ok && /^OK BLANK/.test(r.last)) {
    const v = kv(r.last); ses.blank = { S: v.S, R: v.R, cuv: n };
    const sat = /SAT/.test(r.last);
    out('o3', `S₀ = ${v.S}   R₀ = ${v.R}` + (sat ? '   ¡SATURADO! baja la luz o el tiempo de integración' : ''), sat ? 'err' : 'ok');
  } else out('o3', r.last, 'err');
  saveSession(); render();
}

async function measure(n) {
  if (!ses.dark || !ses.blank) { out('o4', 'Primero haz los pasos 2 (DARK) y 3 (BLANK).', 'err'); return false; }
  if (!(await goCuvette(n, 'o4'))) return false;
  out('o4', `Midiendo cubeta ${n}…`);
  const r = await run('ABS', { timeout: 10000 });
  if (!(r.ok && /^OK A=/.test(r.last))) { out('o4', `Cubeta ${n}: ${r.last}`, 'err'); return false; }
  const v = kv(r.last);
  ses.A[n - 1] = v.A;
  ses.hist.push({ t: new Date().toISOString(), cuv: n, name: ses.names[n - 1], lambda: ses.lambda, A: v.A, S: v.S, R: v.R,
                  D: ses.dark.S, DR: ses.dark.R, S0: ses.blank.S, R0: ses.blank.R });
  out('o4', `Cubeta ${n} (${ses.names[n - 1]}): A = ${v.A.toFixed(3)}`, 'ok');
  saveSession(); render();
  return true;
}

async function measureAll() {
  const list = ses.marks.map((m, i) => (m ? i + 1 : 0)).filter(Boolean);
  if (!list.length) return out('o4', 'Marca al menos una cubeta.', 'err');
  for (const n of list) if (!(await measure(n))) return;
  out('o4', `Listo: ${list.length} cubeta(s) medidas.`, 'ok');
}

async function scan(kind) {
  const a = Number($('sA').value), b = Number($('sB').value), p = Number($('sP').value), n = Number($('sCuv').value);
  if (!(p > 0 && b >= a)) return out('o5', 'Revisa: desde ≤ hasta y paso > 0.', 'err');
  if (!(await goCuvette(n, 'o5'))) return;
  const pts = [];
  const data = { cuv: n, name: ses.names[n - 1], a, b, p, t: new Date().toISOString(), pts };
  if (kind === 'blank') ses.scanBlank = data; else ses.scanSample = data;
  out('o5', `Barriendo ${a}–${b} nm cada ${p} nm…`);
  $('btnStop').disabled = false;
  let started = false;
  const npts = Math.floor((b - a) / p) + 1;
  const r = await run(`SCAN ${a} ${b} ${p}`, {
    timeout: 60000 + npts * 6000,
    done: (l) => { if (/^OK SCAN inicio/.test(l)) started = true; return /^OK SCAN (fin|detenido)/.test(l) || (!started && l.startsWith('ERR')); },
    onData: (l) => { const [, nm, S, R] = l.split(','); pts.push({ nm: +nm, S: +S, R: +R }); drawChart();
                     $('busyText').textContent = `Barriendo… ${pts.length}/${npts}`; },
  });
  $('btnStop').disabled = true;
  out('o5', `${kind === 'blank' ? 'Blanco' : 'Muestra'}: ${pts.length} puntos. ${r.last}`, r.ok ? 'ok' : 'err');
  saveSession(); drawChart();
}

/* ------------------------------------------------------------------ gráfica */
function spectrumA() {
  const bl = ses.scanBlank, sm = ses.scanSample;
  if (!bl || !sm) return null;
  const D = ses.dark ? ses.dark.S : 0, DR = ses.dark ? ses.dark.R : 0;
  const map = new Map(bl.pts.map((q) => [q.nm, q]));
  return sm.pts.filter((q) => map.has(q.nm)).map((q) => {
    const z = map.get(q.nm);
    const s = q.S - D, r = q.R - DR, s0 = z.S - D, r0 = z.R - DR;
    const A = s > 0 && r > 0 && s0 > 0 && r0 > 0 ? -Math.log10((s / r) / (s0 / r0)) : NaN;
    return { nm: q.nm, A };
  });
}

function drawChart() {
  const cv = $('chart'), g = cv.getContext('2d'), W = cv.width, H = cv.height;
  const m = { l: 80, r: 20, t: 34, b: 56 };
  g.clearRect(0, 0, W, H); g.font = '22px system-ui, sans-serif'; g.fillStyle = '#66707d';
  const view = $('sView').value;
  let series = [], ylabel;
  const specA = spectrumA();
  if (view === 'A' && specA) {
    series = [{ name: `A · ${ses.scanSample.name}`, color: '#1d5fa8', pts: specA.map((q) => [q.nm, q.A]) }];
    ylabel = 'Absorbancia';
  } else {
    const sc = ses.scanSample || ses.scanBlank;
    if (view === 'A' && sc) g.fillText('Para A(λ) barre blanco y muestra. Mostrando cuentas:', m.l, 24);
    for (const [s, lbl] of [[ses.scanBlank, 'blanco'], [ses.scanSample, 'muestra']]) {
      if (!s) continue;
      const dash = lbl === 'blanco' ? [8, 6] : [];
      series.push({ name: `S ${lbl}`, color: '#1d5fa8', dash, pts: s.pts.map((q) => [q.nm, q.S]) });
      series.push({ name: `R ${lbl}`, color: '#d9822b', dash, pts: s.pts.map((q) => [q.nm, q.R]) });
    }
    ylabel = 'Cuentas CH0';
  }
  const all = series.flatMap((s) => s.pts).filter((p) => Number.isFinite(p[1]));
  if (!all.length) { g.fillText('Sin datos de espectro todavía.', m.l, H / 2); return; }
  let [x0, x1] = [Math.min(...all.map((p) => p[0])), Math.max(...all.map((p) => p[0]))];
  let [y0, y1] = [Math.min(...all.map((p) => p[1])), Math.max(...all.map((p) => p[1]))];
  if (x0 === x1) { x0 -= 5; x1 += 5; }
  if (ylabel === 'Cuentas CH0') y0 = Math.min(0, y0);
  const pad = (y1 - y0) * 0.08 || 0.1; y0 -= ylabel === 'Cuentas CH0' ? 0 : pad; y1 += pad;
  const X = (x) => m.l + (x - x0) / (x1 - x0) * (W - m.l - m.r);
  const Y = (y) => H - m.b - (y - y0) / (y1 - y0) * (H - m.t - m.b);
  // ejes y rejilla
  g.strokeStyle = '#e6e9ee'; g.lineWidth = 1; g.fillStyle = '#66707d'; g.textAlign = 'center';
  for (const t of ticks(x0, x1, 6)) { g.beginPath(); g.moveTo(X(t), m.t); g.lineTo(X(t), H - m.b); g.stroke(); g.fillText(t, X(t), H - m.b + 26); }
  g.textAlign = 'right';
  for (const t of ticks(y0, y1, 5)) { g.beginPath(); g.moveTo(m.l, Y(t)); g.lineTo(W - m.r, Y(t)); g.stroke(); g.fillText(fmtTick(t), m.l - 8, Y(t) + 7); }
  g.textAlign = 'center'; g.fillText('λ (nm)', (m.l + W - m.r) / 2, H - 8);
  g.save(); g.translate(20, (m.t + H - m.b) / 2); g.rotate(-Math.PI / 2); g.fillText(ylabel, 0, 0); g.restore();
  // series
  let lx = m.l + 10;
  for (const s of series) {
    g.strokeStyle = s.color; g.lineWidth = 3; g.setLineDash(s.dash || []); g.beginPath();
    let pen = false;
    for (const [x, y] of s.pts) { if (!Number.isFinite(y)) { pen = false; continue; } pen ? g.lineTo(X(x), Y(y)) : g.moveTo(X(x), Y(y)); pen = true; }
    g.stroke();
    g.beginPath(); g.moveTo(lx, m.t - 12); g.lineTo(lx + 30, m.t - 12); g.stroke(); g.setLineDash([]);
    g.fillStyle = '#1c2430'; g.textAlign = 'left'; g.fillText(s.name, lx + 36, m.t - 4); lx += 60 + g.measureText(s.name).width;
  }
}
function ticks(a, b, n) {
  const step = niceStep((b - a) / n), out = [];
  for (let t = Math.ceil(a / step) * step; t <= b + 1e-9; t += step) out.push(+t.toFixed(10));
  return out;
}
function niceStep(x) { const e = 10 ** Math.floor(Math.log10(x)), f = x / e; return (f < 1.5 ? 1 : f < 3 ? 2 : f < 7 ? 5 : 10) * e; }
function fmtTick(t) { return Math.abs(t) >= 1000 ? t.toFixed(0) : +t.toPrecision(3); }

/* ------------------------------------------------------------------ CSV */
function download(name, text) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob(['﻿' + text], { type: 'text/csv;charset=utf-8' }));
  a.download = name; document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 2000);
}
const stamp = () => new Date().toISOString().slice(0, 16).replace(/[-:T]/g, '');
const csvCell = (v) => (v == null ? '' : /[",\n]/.test(String(v)) ? `"${String(v).replace(/"/g, '""')}"` : v);

function exportHist() {
  const head = ['fecha_hora', 'cubeta', 'nombre', 'lambda_nm', 'A', 'S', 'R', 'D', 'D_R', 'S0', 'R0'];
  const rows = ses.hist.map((h) => [h.t, h.cuv, h.name, h.lambda, h.A, h.S, h.R, h.D, h.DR, h.S0, h.R0]);
  download(`espectro_muestras_${stamp()}.csv`, [head, ...rows].map((r) => r.map(csvCell).join(',')).join('\n'));
}
function exportScan() {
  const bl = ses.scanBlank, sm = ses.scanSample;
  if (!bl && !sm) return out('o5', 'No hay espectro para exportar.', 'err');
  const A = new Map((spectrumA() || []).map((q) => [q.nm, q.A]));
  const nms = [...new Set([...(bl ? bl.pts : []), ...(sm ? sm.pts : [])].map((q) => q.nm))].sort((x, y) => x - y);
  const f = (s, nm, k) => { const q = s && s.pts.find((z) => z.nm === nm); return q ? q[k] : ''; };
  const rows = nms.map((nm) => [nm, f(bl, nm, 'S'), f(bl, nm, 'R'), f(sm, nm, 'S'), f(sm, nm, 'R'),
                                A.has(nm) && Number.isFinite(A.get(nm)) ? A.get(nm).toFixed(4) : '']);
  const head = ['lambda_nm', 'S0_blanco', 'R0_blanco', 'S_muestra', 'R_muestra', 'A'];
  const meta = `# muestra: ${sm ? sm.name + ' (cubeta ' + sm.cuv + ')' : '-'}; D=${ses.dark ? ses.dark.S : ''}; D_R=${ses.dark ? ses.dark.R : ''}`;
  download(`espectro_barrido_${stamp()}.csv`, [meta, head.join(','), ...rows.map((r) => r.join(','))].join('\n'));
}

/* ------------------------------------------------------------------ interfaz */
function render() {
  $('st1').classList.toggle('done', ses.homed);
  $('st2').classList.toggle('done', !!ses.dark);
  $('st3').classList.toggle('done', !!ses.blank);
  $('st4').classList.toggle('done', ses.hist.length > 0);
  $('st5').classList.toggle('done', !!ses.scanSample);
  if (ses.dark && !$('o2').textContent) out('o2', `D = ${ses.dark.S}   D_R = ${ses.dark.R}`, 'ok');
  if (ses.blank && !$('o3').textContent) out('o3', `S₀ = ${ses.blank.S}   R₀ = ${ses.blank.R} (cubeta ${ses.blank.cuv})`, 'ok');
  if (ses.lambda && !$('inLambda').value) $('inLambda').value = ses.lambda;

  const tb = $('cuvBody');
  if (!tb.children.length) {
    for (let i = 0; i < 6; i++) {
      const tr = document.createElement('tr');
      tr.innerHTML = `<td><input type="checkbox"></td><td>${i + 1}</td><td><input type="text" maxlength="20"></td><td class="a"></td>` +
                     `<td><button>Medir</button></td>`;
      const [chk, name] = tr.querySelectorAll('input');
      chk.onchange = () => { ses.marks[i] = chk.checked; saveSession(); };
      name.onchange = () => { ses.names[i] = name.value.trim() || `C${i + 1}`; saveSession(); };
      tr.querySelector('button').onclick = () => task(`Midiendo cubeta ${i + 1}`, () => measure(i + 1));
      tb.appendChild(tr);
    }
  }
  [...tb.children].forEach((tr, i) => {
    const [chk, name] = tr.querySelectorAll('input');
    chk.checked = ses.marks[i]; if (document.activeElement !== name) name.value = ses.names[i];
    tr.querySelector('.a').textContent = ses.A[i] == null ? '—' : ses.A[i].toFixed(3);
  });

  $('histBody').innerHTML = ses.hist.slice().reverse().map((h) =>
    `<tr><td>${new Date(h.t).toLocaleTimeString()}</td><td>${h.cuv}</td><td>${esc(h.name)}</td><td>${h.lambda ?? '—'}</td>` +
    `<td><b>${h.A.toFixed(3)}</b></td><td>${h.S}</td><td>${h.R}</td></tr>`).join('') ||
    '<tr><td colspan="7" class="hint">Sin medidas todavía.</td></tr>';
  drawChart();
}
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

function log(text, cls) {
  const el = $('log'), atEnd = el.scrollTop + el.clientHeight >= el.scrollHeight - 4;
  const span = document.createElement('span');
  span.textContent = `${new Date().toLocaleTimeString()}  ${text}\n`;
  if (cls === 'err') span.style.color = '#ff9b8f';
  if (cls === 'cmd') span.style.color = '#9fe3a6';
  if (cls === 'sys') span.style.color = '#9aa7b6';
  el.appendChild(span);
  while (el.childNodes.length > 400) el.removeChild(el.firstChild);
  if (atEnd) el.scrollTop = el.scrollHeight;
}

function readCfg() {
  return { host: $('cHost').value.trim().replace(/^\w+:\/\//, '').replace(/[/:].*$/, ''),
           base: $('cBase').value.trim() || 'espectro', user: $('cUser').value.trim(), pass: $('cPass').value,
           remember: $('cRemember').checked };
}

/* Servida por el ESP32 (http://192.168.4.1, http://espectro.local o su IP): el broker está en el mismo equipo. */
const fromEsp = location.protocol === 'http:' && !/^(localhost|127\.0\.0\.1|\[::1\])$/.test(location.hostname);

function init() {
  try {
    const c = JSON.parse(localStorage.getItem(LS_CFG)) || {};
    for (const [k, id] of [['host', 'cHost'], ['base', 'cBase'], ['user', 'cUser'], ['pass', 'cPass']]) if (c[k]) $(id).value = c[k];
    $('cRemember').checked = !!c.remember;
  } catch { /* sin configuración guardada */ }
  if (fromEsp) $('cHost').value = location.hostname;
  if (location.protocol === 'https:') {
    $('connMsg').textContent = 'Esta copia (HTTPS) sirve para el modo demo. Para usar el equipo, conéctate a su red Wi-Fi y abre http://192.168.4.1';
  }

  $('btnConnect').onclick = () => {
    const cfg = readCfg();
    if (!cfg.host || !cfg.user || !cfg.pass) { $('connMsg').textContent = 'Llena equipo, usuario y contraseña.'; return; }
    localStorage.setItem(LS_CFG, JSON.stringify(cfg.remember ? cfg : { host: cfg.host, base: cfg.base, user: cfg.user }));
    connectMqtt(cfg);
  };
  $('btnDemo').onclick = () => { $('connMsg').textContent = ''; connectDemo(); };
  $('btnDisconnect').onclick = disconnect;

  const acts = {
    home: ['HOME', stepHome], lambda: ['Moviendo a λ', stepLambda], dark: ['Oscuridad', stepDark], blank: ['Blanco', stepBlank],
    measureAll: ['Midiendo cubetas', measureAll], scanBlank: ['Barriendo blanco', () => scan('blank')],
    scanSample: ['Barriendo muestra', () => scan('sample')], scanCsv: [null, exportScan],
  };
  document.querySelectorAll('[data-act]').forEach((b) => {
    const [label, fn] = acts[b.dataset.act];
    b.onclick = () => (label ? task(label, fn) : fn());
  });
  $('btnStop').onclick = () => { if (link) link.send('STOP'); };
  $('sView').onchange = drawChart;
  const sendFree = (cmd) => { cmd = cmd.trim(); if (!cmd) return; task(cmd, async () => {
    const r = await run(cmd, { timeout: /^(HOME|CAR|LAMBDA|CSTEP|SSTEP)/i.test(cmd) ? 120000 : 10000,
                               done: (l) => /^(OK|ERR)\b/.test(l) && !/^OK SCAN inicio/.test(l) });
    if (/^OK STATUS/.test(r.last)) { const v = kv(r.last); if (v.lambda > 0) { ses.lambda = v.lambda; saveSession(); } }
  }); };
  $('btnSend').onclick = () => { sendFree($('inCmd').value); $('inCmd').value = ''; };
  $('inCmd').onkeydown = (e) => { if (e.key === 'Enter') $('btnSend').click(); };
  document.querySelectorAll('[data-cmd]').forEach((b) => (b.onclick = () => sendFree(b.dataset.cmd)));
  $('btnCsv').onclick = exportHist;
  $('btnClear').onclick = () => {
    if (!confirm('¿Borrar oscuridad, blanco, historial y espectros de esta sesión? Exporta el CSV antes si lo necesitas.')) return;
    Object.assign(ses, newSession()); saveSession();
    ['o1', 'o2', 'o3', 'o4', 'o5'].forEach((id) => out(id, ''));
    render();
  };

  render();
  if ('serviceWorker' in navigator && location.protocol !== 'file:') navigator.serviceWorker.register('sw.js').catch(() => {});
}

init();
