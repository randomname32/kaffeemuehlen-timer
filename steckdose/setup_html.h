// Einrichtungsseite (WLAN wählen), wird über den Hotspot ausgeliefert.
#pragma once
#include <pgmspace.h>

const char SETUP_HTML[] PROGMEM = R"KMSETUP(<!doctype html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Kaffeemühle einrichten</title>
<style>
body{margin:0;font:17px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:#1d1611;color:#f3e9df;padding:18px}
h1{font-size:22px;margin:0 0 4px}.mute{color:#b3a291;font-size:14px}
.card{background:#2a211a;border:1px solid #3d3127;border-radius:14px;padding:16px;margin:14px 0}
label{display:block;color:#b3a291;font-size:14px;margin:12px 0 4px}
select,input,button{width:100%;box-sizing:border-box;font:inherit;padding:13px;border-radius:10px;border:1px solid #3d3127;background:#16110d;color:#f3e9df}
button{background:#e0a458;color:#1d1611;border:0;font-weight:700;margin-top:14px}
button.sec{background:#3d3127;color:#f3e9df;font-weight:400}
.ok{color:#6fbf73}.bad{color:#e2574c}
.addr{font-size:26px;font-weight:800;word-break:break-all;color:#e0a458;text-decoration:none}
ol{padding-left:22px;margin:8px 0}li{margin:4px 0}
.hidden{display:none}
</style></head><body>
<h1>☕ Kaffeemühle einrichten</h1>
<div class="mute">Verbinde die Kaffeemühle mit deinem WLAN.</div>

<div id="done" class="card hidden">
  <div class="ok" style="font-weight:700">✓ Verbunden mit <span id="dSsid"></span></div>
  <p>Deine Kaffeemühle hat diese Adresse:</p>
  <a class="addr" id="dAddr" href="#"></a>
  <button class="sec" onclick="copyAddr()">Adresse kopieren</button>
  <p class="mute">So geht es weiter:</p>
  <ol class="mute">
    <li>Dieses Fenster schließen. Dein Handy wechselt zurück in dein WLAN.</li>
    <li>Die Adresse im Browser öffnen.</li>
    <li>Dort „Zum Startbildschirm hinzufügen“ wählen. Dann hast du die Mühle als App.</li>
  </ol>
  <p id="jump" class="ok hidden">Der Hotspot schaltet sich jetzt ab. Sobald dein Handy wieder in deinem WLAN ist,
    geht es hier automatisch zur Kaffeemühle weiter …</p>
  <button id="goBtn" onclick="finish()">Zur Kaffeemühle wechseln</button>
  <button class="sec" onclick="$('form').classList.remove('hidden');this.classList.add('hidden')">Anderes WLAN wählen</button>
</div>

<div id="form" class="card">
  <label>1. Dein WLAN</label>
  <select id="ssid" onchange="other()"><option value="">Suche Netzwerke …</option></select>
  <input id="ssidOther" class="hidden" placeholder="Name des WLANs" style="margin-top:8px">
  <label>2. WLAN-Passwort</label>
  <input id="pass" type="password" autocomplete="off">
  <label style="display:flex;gap:8px;align-items:center;margin-top:8px"><input type="checkbox" style="width:auto" onchange="pass.type=this.checked?'text':'password'"> Passwort anzeigen</label>
  <button onclick="save()">3. Verbinden</button>
  <button class="sec" onclick="scan(true)">Netzwerke neu suchen</button>
</div>

<div id="msg" class="card hidden"></div>

<script>
const $ = id => document.getElementById(id);
let polling = null, lostCount = 0;
function other() { $('ssidOther').classList.toggle('hidden', $('ssid').value !== '*'); }
function show(html, cls) { $('msg').innerHTML = html; $('msg').className = 'card ' + (cls || ''); }
async function scan(again) {
  if (again) { $('ssid').innerHTML = '<option value="">Suche Netzwerke …</option>'; }
  try {
    const r = await fetch('/setup/scan' + (again ? '?neu=1' : '')); const list = await r.json();
    $('ssid').innerHTML = '<option value="">Bitte wählen …</option>' +
      list.map(n => `<option value="${n.ssid.replace(/"/g, '&quot;')}">${n.ssid.replace(/</g, '&lt;')} ${'▂▄▆█'.slice(0, n.bars)}${n.open ? ' (offen)' : ''}</option>`).join('') +
      '<option value="*">Anderes WLAN (Name eingeben) …</option>';
  } catch (e) { $('ssid').innerHTML = '<option value="*">Anderes WLAN (Name eingeben) …</option>'; other(); }
}
async function save() {
  const ssid = $('ssid').value === '*' ? $('ssidOther').value.trim() : $('ssid').value;
  if (!ssid) return show('Bitte zuerst ein WLAN auswählen.', 'bad');
  show('Verbinde mit „' + ssid.replace(/</g, '&lt;') + '“ …');
  await fetch('/setup/save', {method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify({ssid, pass: $('pass').value})});
  lostCount = 0; clearInterval(polling); polling = setInterval(status, 1000);
}
async function status() {
  let s;
  try { s = await (await fetch('/setup/status')).json(); lostCount = 0; }
  catch (e) {
    if (++lostCount > 4) show('Die Verbindung zum Hotspot ist kurz abgerissen. Verbinde dein Handy wieder mit „Kaffeemuehle-Setup“. Dann steht hier die Adresse.', 'bad');
    return;
  }
  if (s.state === 'ok') { clearInterval(polling); done(s); finish(); }
  else if (s.state === 'fail') { clearInterval(polling); show('Verbindung mit „' + s.ssid.replace(/</g, '&lt;') + '“ hat nicht geklappt. Stimmt das Passwort? Bitte nochmal versuchen.', 'bad'); }
}
let target = null;
// Hotspot abschalten lassen, dann die neue Adresse abfragen, bis das Handy zurück im Heim-WLAN ist
async function finish() {
  if (!target) return;
  $('jump').classList.remove('hidden'); $('goBtn').classList.add('hidden');
  try { await fetch('/setup/finish', {method: 'POST'}); } catch (e) {}
  const probe = async () => {
    const ctl = new AbortController(); const t = setTimeout(() => ctl.abort(), 1500);
    try { await fetch(target + '/api/state', {mode: 'no-cors', cache: 'no-store', signal: ctl.signal}); location.href = target + '/'; }
    catch (e) { setTimeout(probe, 1500); } finally { clearTimeout(t); }
  };
  setTimeout(probe, 3000);
}
function done(s) {
  target = 'http://' + s.ip;
  $('dSsid').textContent = s.ssid; $('dAddr').textContent = 'http://' + s.ip; $('dAddr').href = 'http://' + s.ip;
  $('done').classList.remove('hidden'); $('msg').classList.add('hidden'); $('form').classList.add('hidden');
}
function copyAddr() {
  const t = $('dAddr').textContent;
  const manual = () => { show('Kopieren ging nicht automatisch. Die Adresse lange antippen und kopieren:<br><b style="user-select:all">' + t + '</b>'); };
  if (navigator.clipboard) navigator.clipboard.writeText(t).then(() => show('Adresse kopiert.', 'ok'), manual);
  else manual();
}
fetch('/setup/status').then(r => r.json()).then(s => { if (s.state === 'ok') done(s); }).catch(() => {});
scan(false);
</script></body></html>)KMSETUP";
