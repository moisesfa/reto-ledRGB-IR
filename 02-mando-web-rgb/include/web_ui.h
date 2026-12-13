#pragma once

#include <Arduino.h>

// Interfaz web del mando virtual (3 columnas x 7 filas, tema oscuro responsive).
// Se sirve directamente desde flash con server.send_P() y consume /api/buttons
// para construir la rejilla, de modo que la tabla NEC tenga una sola fuente de verdad.
static const char WEB_UI_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0b0f14">
<meta name="apple-mobile-web-app-capable" content="yes">
<title>StickS3 · Mando RGB</title>
<style>
:root{
  --bg:#0b0f14; --panel:#121a23; --line:#22303f; --txt:#e9f0f7;
  --dim:#8ea3b8; --ok:#4ade80; --warn:#fbbf24; --bad:#f87171;
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{
  background:radial-gradient(1100px 520px at 50% -12%,#172633 0%,var(--bg) 62%);
  color:var(--txt);font-family:system-ui,-apple-system,"Segoe UI",Roboto,Helvetica,Arial,sans-serif;
  display:flex;flex-direction:column;align-items:center;gap:12px;
  padding:14px 12px calc(18px + env(safe-area-inset-bottom));
}
header{width:100%;max-width:460px;display:flex;flex-direction:column;gap:8px}
h1{margin:0;font-size:19px;font-weight:700;letter-spacing:.2px;display:flex;align-items:center;gap:8px}
h1 .dot{width:9px;height:9px;border-radius:50%;background:var(--ok);box-shadow:0 0 10px var(--ok)}
h1 small{font-size:12px;font-weight:500;color:var(--dim);margin-left:auto}
#sub{color:var(--dim);font-size:12px}
.clock{
  width:100%;max-width:460px;text-align:center;font-size:42px;font-weight:750;
  line-height:1.05;letter-spacing:.06em;font-variant-numeric:tabular-nums;
  color:var(--txt);text-shadow:0 0 24px #38bdf855;padding:2px 0 4px;
}
.clock[hidden]{display:none}
.status{
  display:grid;grid-template-columns:repeat(3,1fr);gap:8px;width:100%;max-width:460px;
  background:linear-gradient(180deg,#141e29,#101821);border:1px solid var(--line);
  border-radius:14px;padding:10px 12px;
}
.status div{display:flex;flex-direction:column;gap:2px;min-width:0}
.status b{font-size:13px;font-weight:650;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.status span{font-size:10px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;width:100%;max-width:460px}
.key{
  position:relative;aspect-ratio:1.22/1;border:1px solid var(--line);border-radius:16px;
  background:linear-gradient(180deg,#1b2836,#111a23);color:var(--txt);font:inherit;
  display:flex;flex-direction:column;align-items:center;justify-content:center;gap:3px;
  cursor:pointer;overflow:hidden;padding:6px;touch-action:manipulation;user-select:none;
  box-shadow:inset 0 1px 0 #ffffff12,0 6px 14px #0005;
  transition:transform .07s ease,border-color .18s,box-shadow .18s;
}
.key::before{
  content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;
  background:radial-gradient(130% 105% at 50% 0%,var(--c,#64748b) 0%,transparent 72%);
  opacity:.30;
}
.key .name{position:relative;font-size:17px;font-weight:700;line-height:1;text-shadow:0 1px 2px #0008}
.key .cmd{position:relative;font-size:10px;color:var(--dim);font-variant-numeric:tabular-nums}
.key .chip{position:absolute;top:6px;right:7px;width:6px;height:6px;border-radius:50%;background:var(--c);box-shadow:0 0 8px var(--c)}
.key:active,.key.sent{
  transform:scale(.94);border-color:var(--c);
  box-shadow:0 0 0 1px var(--c),0 0 22px -2px var(--c);
}
.hint{
  width:100%;max-width:460px;color:var(--dim);font-size:12px;line-height:1.45;
  display:flex;gap:8px;align-items:flex-start;padding:0 2px;
}
.hint b{color:var(--txt);font-weight:600}
.schedule{
  width:100%;max-width:460px;background:linear-gradient(180deg,#141e29,#101821);
  border:1px solid var(--line);border-radius:14px;padding:12px;display:none;
}
.schedule h2{margin:0 0 8px;font-size:15px}
.sched-meta{font-size:12px;color:var(--dim);margin-bottom:10px}
.sched-form{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.sched-form label{font-size:10px;color:var(--dim);display:flex;flex-direction:column;gap:4px}
.sched-form select,.sched-form input,.sched-form button{
  min-width:0;border:1px solid var(--line);border-radius:8px;background:#0b121a;color:var(--txt);
  font:inherit;padding:8px;
}
.sched-form button{grid-column:1/-1;background:#173044;border-color:#28506a;font-weight:650}
.days{grid-column:1/-1;display:flex;flex-wrap:wrap;gap:4px 10px;margin:0;padding:8px 10px;border:1px solid var(--line);border-radius:8px}
.days legend{font-size:10px;color:var(--dim);padding:0 4px}
.days label{display:flex;flex-direction:row;align-items:center;gap:3px;font-size:12px;color:var(--txt)}
.days input{accent-color:var(--ok);margin:0}
.sched-list{display:flex;flex-direction:column;gap:6px;margin-top:10px}
.sched-row{display:flex;align-items:center;gap:8px;background:#0b121a;border-radius:8px;padding:8px;font-size:12px}
.sched-row .label{flex:1}
.sched-row button{border:0;color:var(--bad);background:transparent;font:inherit;padding:4px}
.sched-row input{accent-color:var(--ok)}
#nextEvent{color:var(--ok)}
#toast{
  position:fixed;left:50%;bottom:calc(18px + env(safe-area-inset-bottom));transform:translate(-50%,24px);
  background:#0f1922;border:1px solid var(--line);color:var(--txt);padding:9px 16px;border-radius:999px;
  font-size:13px;box-shadow:0 12px 30px #0008;opacity:0;pointer-events:none;transition:.18s ease;white-space:nowrap;
}
#toast.show{opacity:1;transform:translate(-50%,0)}
@media(min-width:520px){.key .name{font-size:19px}}
</style>
</head>
<body>
<header>
  <h1><span class="dot" id="netdot"></span>Mando RGB <small id="ssid">StickS3-RGB</small></h1>
  <div id="sub">Cargando teclas…</div>
</header>

<div class="clock" id="clock" aria-label="Hora del reloj" hidden>--:--</div>

<section class="status">
  <div><span>Batería</span><b id="bat">—</b></div>
  <div><span>Conectados</span><b id="clients">—</b></div>
  <div><span>Último envío</span><b id="last">—</b></div>
</section>

<section class="schedule" id="schedule">
  <h2>Horarios</h2>
  <div class="sched-meta" id="rtcInfo">RTC —</div>
  <div class="sched-meta" id="nextEvent">Próximo evento: —</div>
  <form class="sched-form" id="schedForm">
    <label>Hora<input id="schedTime" type="time" required></label>
    <label>Tecla<select id="schedButton" required></select></label>
    <fieldset class="days">
      <legend>Repetir los días</legend>
      <label><input type="checkbox" name="weekday" value="1" checked>L</label>
      <label><input type="checkbox" name="weekday" value="2" checked>M</label>
      <label><input type="checkbox" name="weekday" value="4" checked>X</label>
      <label><input type="checkbox" name="weekday" value="8" checked>J</label>
      <label><input type="checkbox" name="weekday" value="16" checked>V</label>
      <label><input type="checkbox" name="weekday" value="32" checked>S</label>
      <label><input type="checkbox" name="weekday" value="64" checked>D</label>
    </fieldset>
    <button type="submit">Guardar horario</button>
  </form>
  <div class="sched-list" id="schedList"></div>
</section>

<main class="grid" id="grid" aria-label="Teclas del mando"></main>

<div class="hint">
  <span>📡</span>
  <div>Conectado a la red WiFi <b>StickS3-RGB</b>. Apunta el <b>borde superior</b> del StickS3 (el lado opuesto al USB-C) hacia la bombilla. <b>Mantén pulsada</b> una tecla para repetir el envío a distancia.</div>
</div>

<div id="toast" role="status" aria-live="polite"></div>

<script>
"use strict";
const grid = document.getElementById('grid');
const toastEl = document.getElementById('toast');
const scheduleEl = document.getElementById('schedule');
const clockEl = document.getElementById('clock');
const schedList = document.getElementById('schedList');
const schedButton = document.getElementById('schedButton');
const weekdayNames = ['L', 'M', 'X', 'J', 'V', 'S', 'D'];
const els = {
  sub: document.getElementById('sub'),
  bat: document.getElementById('bat'),
  clients: document.getElementById('clients'),
  last: document.getElementById('last'),
  ssid: document.getElementById('ssid'),
  netdot: document.getElementById('netdot')
};
let buttons = [];
let toastTimer = 0;

function toast(msg, bad) {
  toastEl.textContent = msg;
  toastEl.style.borderColor = bad ? '#7f1d1d' : '';
  toastEl.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toastEl.classList.remove('show'), 1600);
}

function daysLabel(mask) {
  return weekdayNames.filter((_, i) => mask & (1 << i)).join(' ');
}

function makeKey(b) {
  const el = document.createElement('button');
  el.type = 'button';
  el.className = 'key';
  el.dataset.id = b.id;
  el.style.setProperty('--c', b.color);
  el.setAttribute('aria-label', b.name + ' (' + b.commandHex + ')');
  el.innerHTML =
    '<span class="chip"></span>' +
    '<span class="name"></span>' +
    '<span class="cmd"></span>';
  el.querySelector('.name').textContent = b.name;
  el.querySelector('.cmd').textContent = b.commandHex;
  // Mantener pulsado repite el envío (como el mando físico); ayuda a distancia.
  el.addEventListener('pointerdown', (e) => {
    e.preventDefault();
    try { el.setPointerCapture(e.pointerId); } catch (err) {}
    startHold(b, el);
  });
  el.addEventListener('pointerup', stopHold);
  el.addEventListener('pointercancel', stopHold);
  el.addEventListener('lostpointercapture', stopHold);
  el.addEventListener('contextmenu', (e) => e.preventDefault());
  return el;
}

let holdTimer = 0;
function startHold(b, el) {
  send(b, el);
  clearInterval(holdTimer);
  holdTimer = setInterval(() => send(b, el), 300);
}
function stopHold() {
  clearInterval(holdTimer);
  holdTimer = 0;
}

async function loadButtons() {
  const res = await fetch('/api/buttons', {cache: 'no-store'});
  if (!res.ok) throw new Error('HTTP ' + res.status);
  const data = await res.json();
  buttons = data.buttons || [];
  schedButton.textContent = '';
  for (const b of buttons) {
    const option = document.createElement('option');
    option.value = b.id;
    option.textContent = b.name;
    schedButton.appendChild(option);
  }
  grid.textContent = '';
  for (const b of buttons) grid.appendChild(makeKey(b));
  els.sub.textContent = buttons.length + ' teclas · NEC 38 kHz · ' + (data.addressHex || '0x0000');
}

async function send(b, el) {
  el.classList.add('sent');
  setTimeout(() => el.classList.remove('sent'), 140);
  try {
    const res = await fetch('/api/send', {
      method: 'POST',
      headers: {'Content-Type': 'application/x-www-form-urlencoded'},
      body: 'id=' + encodeURIComponent(b.id)
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || ('HTTP ' + res.status));
    toast('▶ ' + b.name + ' · ' + b.commandHex);
    els.last.textContent = b.name;
    pollStatus();
  } catch (err) {
    toast('⚠ ' + err.message, true);
  }
}

async function pollStatus() {
  try {
    const res = await fetch('/api/status', {cache: 'no-store'});
    if (!res.ok) throw new Error('HTTP ' + res.status);
    const s = await res.json();
    els.bat.textContent = (s.batteryPercent >= 0 ? s.batteryPercent + '%' : 'USB') +
                          (s.batteryMv > 0 ? ' · ' + (s.batteryMv / 1000).toFixed(2) + 'V' : '');
    els.clients.textContent = s.clients;
    els.last.textContent = s.lastButton ? (s.lastButton.name + ' · ' + s.lastButton.commandHex) : '—';
    scheduleEl.style.display = s.rtc && s.rtc.ready ? 'block' : 'none';
    clockEl.hidden = !(s.rtc && s.rtc.ready && s.rtc.valid);
    if (s.rtc && s.rtc.ready) {
      if (s.rtc.valid) {
        clockEl.textContent = String(s.rtc.hour).padStart(2, '0') + ':' +
                              String(s.rtc.minute).padStart(2, '0');
        els.sub.textContent = buttons.length + ' teclas NEC · reloj en hora';
      } else {
        els.sub.textContent = 'RTC detectado · esperando puesta en hora';
      }
      if (!window.rtcSyncStarted) {
        window.rtcSyncStarted = true;
        syncRtc();
      }
      loadSchedule();
    }
    els.ssid.textContent = s.ssid || 'StickS3-RGB';
    els.netdot.style.background = 'var(--ok)';
    els.netdot.style.boxShadow = '0 0 10px var(--ok)';
  } catch (err) {
    els.netdot.style.background = 'var(--bad)';
    els.netdot.style.boxShadow = '0 0 10px var(--bad)';
  }
}

async function syncRtc() {
  try {
    // Guarda la hora de pared local en el RTC (DS3234 no almacena zona horaria).
    const epoch = Math.floor((Date.now() - new Date().getTimezoneOffset() * 60000) / 1000);
    const res = await fetch('/api/rtc', {
      method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'},
      body:'epoch=' + epoch
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || 'No se pudo sincronizar el RTC');
    toast('Reloj sincronizado con este dispositivo');
    pollStatus();
  } catch (err) {
    toast('⚠ ' + err.message, true);
  }
}

async function loadSchedule() {
  try {
    const res = await fetch('/api/schedule', {cache:'no-store'});
    if (!res.ok) throw new Error('HTTP ' + res.status);
    const data = await res.json();
    document.getElementById('rtcInfo').textContent = data.rtcValid ?
      'RTC en hora · ' + data.entries.length + ' horario(s)' :
      'Hora no válida · sincroniza el reloj desde el navegador';
    document.getElementById('nextEvent').textContent = data.next ?
      'Próximo: ' + String(data.next.hour).padStart(2,'0') + ':' +
      String(data.next.minute).padStart(2,'0') + ' · ' + data.next.name +
      (data.next.inMinutes === 0 ? ' (este minuto)' : ' · en ' + data.next.inMinutes + ' min') :
      'Próximo evento: —';
    schedList.textContent = '';
    for (const entry of data.entries) {
      const row = document.createElement('div');
      row.className = 'sched-row';
      const enabled = document.createElement('input');
      enabled.type = 'checkbox'; enabled.checked = entry.enabled;
      enabled.setAttribute('aria-label', 'Activar horario');
      enabled.addEventListener('change', () => updateSchedule({id:entry.id, enabled:enabled.checked}));
      const label = document.createElement('span');
      label.className = 'label';
      label.textContent = String(entry.hour).padStart(2,'0') + ':' +
        String(entry.minute).padStart(2,'0') + ' · ' + entry.name +
        ' · ' + daysLabel(entry.daysMask);
      const remove = document.createElement('button');
      remove.type = 'button'; remove.textContent = 'Eliminar';
      remove.addEventListener('click', () => deleteSchedule(entry.id));
      row.append(enabled, label, remove);
      schedList.appendChild(row);
    }
  } catch (err) { console.warn('schedule', err); }
}

async function updateSchedule(fields, method='POST') {
  const body = new URLSearchParams(fields);
  try {
    const res = await fetch('/api/schedule', {method, headers:{'Content-Type':'application/x-www-form-urlencoded'}, body});
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || 'Error al guardar horario');
    toast('Horario actualizado'); loadSchedule();
  } catch (err) { toast('⚠ ' + err.message, true); loadSchedule(); }
}
async function deleteSchedule(id) {
  try {
    const res = await fetch('/api/schedule?id=' + encodeURIComponent(id), {method:'DELETE'});
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || 'No se pudo eliminar');
    toast('Horario eliminado'); loadSchedule();
  } catch (err) { toast('⚠ ' + err.message, true); }
}
document.getElementById('schedForm').addEventListener('submit', (event) => {
  event.preventDefault();
  const [hour, minute] = document.getElementById('schedTime').value.split(':').map(Number);
  const daysMask = Array.from(document.querySelectorAll('input[name="weekday"]:checked'))
    .reduce((mask, input) => mask | Number(input.value), 0);
  if (!daysMask) { toast('Selecciona al menos un día', true); return; }
  updateSchedule({hour, minute, buttonId:Number(schedButton.value), daysMask, enabled:true});
});

loadButtons().then(pollStatus).catch(err => {
  els.sub.textContent = 'No se pudo cargar la tabla de teclas: ' + err.message;
});
setInterval(pollStatus, 2000);
</script>
</body>
</html>)HTML";
