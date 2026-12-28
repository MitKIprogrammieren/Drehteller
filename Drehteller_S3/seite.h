#pragma once
#include <Arduino.h>
static const char SEITE[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="Drehteller">
<title>Drehteller</title><style>
:root{--g:#f4efe5;--k:#fffdf8;--t:#2b2622;--n:#6f655b;--l:#ddd3c3;--a:#a9482a;--at:#fff}
@media(prefers-color-scheme:dark){:root{--g:#1d1a17;--k:#292521;--t:#f3ece1;--n:#b3a798;--l:#443d36;--a:#e08a68;--at:#26130b}}
*{box-sizing:border-box}body{margin:0;background:var(--g);color:var(--t);font:17px/1.4 -apple-system,system-ui,sans-serif;padding:env(safe-area-inset-top) 18px 40px}
main{max-width:440px;margin:auto}header{display:flex;justify-content:space-between;align-items:baseline;padding:16px 0 4px}
h1{font-size:22px;margin:0}h2{font-size:17px;margin:0 0 12px}#netz{color:var(--n);font-size:14px}
#dial{display:block;width:78%;margin:4px auto}#teller{transition:transform .5s linear;transform-origin:100px 100px}
#stand{text-align:center;min-height:24px;color:var(--n);margin:0 0 14px}
section{border-top:1px solid var(--l);padding:18px 0}
button,input{font:inherit;color:inherit;min-height:48px;border-radius:10px;border:1px solid var(--l);background:var(--k)}
button{padding:0 14px;cursor:pointer;touch-action:manipulation}button:active{opacity:.65}
.r{display:flex;gap:10px}.r>*{flex:1;min-width:0}.h{background:var(--a);color:var(--at);border-color:var(--a);font-weight:600}
.an{border:2px solid var(--a);font-weight:600}#stop{width:100%;margin:10px 0 20px;font-weight:600}
label{display:block;font-size:14px;color:var(--n)}input{width:100%;padding:0 12px;margin-top:4px;font-size:17px;color:var(--t)}
.m{margin-top:12px}p.k{font-size:14px;color:var(--n);margin:10px 0 0}summary{padding:4px 0;font-weight:600;cursor:pointer}
#f{color:var(--a);text-align:center;margin:0}
.pz{display:flex;gap:12px;padding:11px 0;border-top:1px solid var(--l);font-size:15px}.pz:first-child{border-top:0}
.pz time{color:var(--n);flex:0 0 64px;font-size:14px;font-variant-numeric:tabular-nums}.pz b{display:block}.pz span{color:var(--n);font-size:14px}.pz.w b{color:var(--a)}
dl{margin:0}dl div{display:flex;justify-content:space-between;padding:5px 0}dt{color:var(--n)}dd{margin:0;font-weight:600;font-variant-numeric:tabular-nums}
</style></head><body><main>
<header><h1>Drehteller</h1><span id="netz"></span></header>
<svg id="dial" viewBox="0 -14 200 210" role="img" aria-label="Stellung des Tellers">
<path d="M100 5l6 -11h-12z" fill="var(--a)"/>
<g id="teller"><path d="M65.2 16h69.6L184 65.2v69.6L134.8 184H65.2L16 134.8V65.2z" fill="var(--k)" stroke="var(--l)" stroke-width="2" stroke-linejoin="round"/>
<g fill="var(--t)" font-size="13" font-weight="600" text-anchor="middle" id="zahlen"></g><circle cx="100" cy="100" r="3" fill="var(--l)"/></g>
</svg>
<p id="stand" aria-live="polite">Verbinde …</p><p id="f" role="alert"></p>
<div class="r"><button class="h" onclick="los('dreh',{r:-1})">↺ Links</button><button class="h" onclick="los('dreh',{r:1})">Rechts ↻</button></div>
<button id="stop" onclick="los('stop')">Anhalten</button>
<section><h2>Tempo</h2><div class="r" id="tempo">
<button data-s="140">Langsam</button><button data-s="70">Mittel</button><button data-s="40">Schnell</button></div>
<p class="k" id="tt"></p></section>
<section><h2>Dauerlauf nach dem Einschalten</h2><div class="r" id="auto">
<button data-r="-1">↺ Links</button><button data-r="0">Aus</button><button data-r="1">Rechts ↻</button></div>
<p class="k">Dreht mit dem gewählten Tempo von allein los, sobald er Strom bekommt.</p></section>
<section><h2>Für den 3D-Scan</h2><div class="r">
<label>Fotos pro Runde<input id="n" type="number" inputmode="numeric" min="4" max="180" value="36"></label>
<label>Pause in Sekunden<input id="p" type="number" inputmode="decimal" min="0.5" max="60" step="0.5" value="3"></label></div>
<button class="h m" style="width:100%" onclick="scan()">Scan starten</button>
<p class="k">Der Teller hält für jedes Foto an. Das Foto löst du am Handy selbst aus.</p></section>
<section><h2>Schrittweise</h2><div class="r">
<button onclick="los('winkel',{g:-90})">−90°</button><button onclick="los('winkel',{g:-10})">−10°</button><button onclick="los('winkel',{g:10})">+10°</button><button onclick="los('winkel',{g:90})">+90°</button></div>
<button class="m" style="width:100%" onclick="los('null')">Diese Stellung als 0° merken</button></section>
<section><h2>Zustand</h2><dl><div><dt>Umdrehungen</dt><dd id="um"></dd></div><div><dt>ESP-Chip (ungefähr)</dt><dd id="te"></dd></div></dl><button class="m" style="width:100%" onclick="confirm('Umdrehungen auf 0 setzen?')&&los('rundennull')">Umdrehungen auf 0 setzen</button></section>
<section><h2>Protokoll</h2><div id="pl"></div><div class="r m"><button id="pa" hidden onclick="alle=!alle;malLog()"></button><button onclick="leeren()">Protokoll leeren</button></div></section>
<section><details><summary>Einstellungen</summary>
<label class="m">WLAN-Name<input id="ssid" autocomplete="off" autocapitalize="off"></label>
<label class="m">WLAN-Passwort<input id="pw" type="password" autocomplete="off"></label>
<button class="m" style="width:100%" onclick="wlan()">WLAN speichern und neu starten</button>
<label class="m">Schritte pro Runde<input id="spr" type="number" inputmode="numeric"></label>
<button class="m" style="width:100%" onclick="los('schritte',{n:$('spr').value})">Schritte speichern</button>
<p class="k">Kommt der Teller nach genau einer Runde zu kurz, den Wert erhöhen. Fährt er zu weit, verringern.</p>
<h2 style="margin-top:24px">Updates</h2>
<button class="h" id="sb" style="width:100%" onclick="suche()">Nach Updates suchen</button>
<p class="k" id="ss" role="status"></p>
<details class="m"><summary style="font-weight:400">Datei von Hand aufspielen</summary>
<p class="k" id="ph"></p>
<label class="m">Update-Passwort<input id="upw" type="password" autocomplete="off"></label>
<label class="m">Neues Passwort festlegen<input id="npw" type="password" autocomplete="off"></label>
<button class="m" style="width:100%" onclick="passwort()">Passwort speichern</button>
<label class="m">Programmdatei (drehteller.bin)<input id="bin" type="file" style="padding:10px 12px"></label>
<button class="m" id="ub" style="width:100%" onclick="update()">Datei aufspielen</button>
<p class="k" id="us" role="status"></p></details>
<p class="k">Installierte Version: <span id="ver"></span></p>
</details></section></main><script>
const $=i=>document.getElementById(i);let z=null,uhr,log=[],logNr=-1,alle=false;
const GRUND={1:'Strom eingeschaltet',3:'Neustart durch Einstellung oder Update',4:'Neustart nach Programmfehler',5:'Neustart: Programm hing',6:'Neustart: Programm hing',7:'Neustart: Programm hing',9:'Spannung war zu niedrig. Netzteil und Kabel prüfen.'};
function text(e){const [,,art,a,b]=e;switch(art){
case 1:return['Eingeschaltet',GRUND[a]||'Neustart, Grund unbekannt',a>=4&&a<=9&&a!=8];
case 2:return[`Dreht nach ${a<0?'links':'rechts'}`,`${b} Sekunden pro Runde`];
case 3:return['Angehalten',''];
case 4:return['Scan gestartet',`${a} Fotos`];
case 5:return['Scan fertig',`${a} Fotos`];
case 6:return['WLAN-Verbindung weg','',1];
case 7:return['WLAN wieder da',`Nach ${a} Sekunden`];
case 8:return['Heim-WLAN nicht gefunden','Eigenes WLAN „Drehteller“ gestartet',1]}
return['Eintrag '+art,'']}
function wann(e){if(!e[0]){const m=Math.floor(e[1]/60);return`+${Math.floor(m/60)}:${String(m%60).padStart(2,'0')} h`}
const d=new Date(e[0]*1000),u=d.toLocaleTimeString('de-DE',{hour:'2-digit',minute:'2-digit'});
return d.toDateString()==new Date().toDateString()?u:d.toLocaleDateString('de-DE',{day:'2-digit',month:'2-digit'})+' '+u}
function malLog(){$('pl').innerHTML=log.length?log.slice(0,alle?99:5).map(e=>{const [t,u,w]=text(e);
return`<div class="pz${w?' w':''}"><time>${wann(e)}</time><div><b>${t}</b><span>${u}</span></div></div>`}).join(''):'<p class="k">Noch keine Einträge.</p>';
$('pa').hidden=log.length<6;$('pa').textContent=alle?'Weniger zeigen':`Alle ${log.length} zeigen`}
async function holLog(n){try{const a=await fetch('/api/log',{cache:'no-store'});if(!a.ok)return;log=await a.json();logNr=n;malLog()}catch(e){}}
function leeren(){if(log.length&&confirm('Alle Einträge im Protokoll löschen?'))los('logleer')}
for(let i=0;i<8;i++)$('zahlen').innerHTML+=`<text x="100" y="33" transform="rotate(${i*45} 100 100)">${i+1}</text>`;
async function los(b,o={}){clearTimeout(uhr);try{const a=await fetch('/api/'+b,{method:'POST',body:new URLSearchParams(o)});
$('f').textContent=a.ok?'':await a.text();}catch(e){$('f').textContent='Drehteller antwortet nicht.'}hol()}
function scan(){los('scan',{n:$('n').value,p:$('p').value})}
function wlan(){if(!$('ssid').value){$('f').textContent='Bitte zuerst den WLAN-Namen eintragen.';scrollTo(0,0);return}
los('wlan',{s:$('ssid').value,p:$('pw').value})}
const auth=()=>'Basic '+btoa('update:'+$('upw').value),warte=t=>new Promise(r=>setTimeout(r,t));
async function suche(){const b=$('sb'),u=t=>$('ss').textContent=t;b.disabled=true;
if(b.dataset.neu)return installiere(+b.dataset.neu);u('Suche …');
try{const a=await fetch('/api/suche',{method:'POST'});if(!a.ok)u(await a.text());else{const j=await a.json();
if(j.neu>j.hier){b.dataset.neu=j.neu;b.textContent=`Version ${j.neu} installieren`;u(`Version ${j.neu} ist da. Installiert ist Version ${j.hier}.`)}else u('Alles aktuell.')}}
catch(e){u('Drehteller antwortet nicht.')}b.disabled=false}
async function installiere(n){const b=$('sb'),u=t=>$('ss').textContent=t;clearTimeout(uhr);
try{const a=await fetch('/api/install',{method:'POST'});if(!a.ok){u(await a.text());b.disabled=false;return hol()}}catch(e){u('Drehteller antwortet nicht.');b.disabled=false;return hol()}
u('Wird installiert. Das dauert etwa eine Minute, Strom nicht abziehen.');
for(let i=0;i<60;i++){await warte(3000);try{const s=await(await fetch('/api/stand',{cache:'no-store',signal:AbortSignal.timeout(2500)})).json();
if(s.version>=n){u('Fertig, die Seite lädt neu.');await warte(800);return location.reload()}if(s.updfehler){u(s.updfehler);break}}catch(e){}
if(i==59)u('Der Drehteller meldet sich nicht. Bitte Strom kurz abziehen und die Seite neu laden.')}
b.disabled=false;hol()}
async function passwort(){const u=t=>$('us').textContent=t;try{const a=await fetch('/api/passwort',{method:'POST',headers:{Authorization:auth()},body:new URLSearchParams({neu:$('npw').value})});
if(a.ok){$('upw').value=$('npw').value;$('npw').value='';u('Passwort gespeichert.')}else u(await a.text())}catch(e){u('Drehteller antwortet nicht.')}hol()}
function update(){const d=$('bin').files[0],u=t=>$('us').textContent=t;
if(!d)return u('Bitte zuerst die Programmdatei auswählen.');
const x=new XMLHttpRequest(),f=new FormData();f.append('datei',d);clearTimeout(uhr);$('ub').disabled=true;
x.open('POST','/api/update');x.setRequestHeader('Authorization',auth());
x.upload.onprogress=e=>u(`${Math.round(e.loaded/e.total*100)} % übertragen. Strom nicht abziehen.`);
x.onload=()=>{if(x.status==200){u('Fertig. Der Drehteller startet neu …');setTimeout(()=>location.reload(),15000)}else{u(x.responseText);$('ub').disabled=false;hol()}};
x.onerror=()=>{u('Verbindung abgebrochen. Das alte Programm bleibt erhalten.');$('ub').disabled=false;hol()};x.send(f)}
$('tempo').onclick=e=>{const s=e.target.dataset.s;if(s)los('tempo',{s})};
$('auto').onclick=e=>{const r=e.target.dataset.r;if(r)los('auto',{r})};
async function hol(){clearTimeout(uhr);if(document.hidden)return;try{const a=await fetch('/api/stand',{cache:'no-store'});zeig(await a.json())}
catch(e){$('stand').textContent='Keine Verbindung zum Drehteller'}clearTimeout(uhr);uhr=setTimeout(hol,z&&z.lauf?1000:3000)}
function zeig(s){z=s;const w=((s.winkel%360)+360)%360;
$('teller').style.transform=`rotate(${s.winkel}deg)`;
$('stand').textContent=s.scan?(s.lauf?`Fährt zu Foto ${s.foto} von ${s.fotos}`:`Foto ${s.foto} von ${s.fotos}: jetzt auslösen`):(s.lauf?'Dreht':'Steht')+` bei ${w.toFixed(0)}°`;
if(s.log!=logNr)holLog(s.log);$('um').textContent=s.runden.toLocaleString('de-DE',{minimumFractionDigits:1,maximumFractionDigits:1});$('te').textContent=`${s.tesp} °C`;$('netz').textContent=s.netz;$('ver').textContent=s.version;$('ph').textContent=s.pwda?'Nur nötig, wenn das automatische Update nicht klappt.':'Lege zuerst ein eigenes Passwort fest, mindestens 8 Zeichen.';document.querySelectorAll('#tempo button').forEach(b=>{const n=b.dataset.s==s.tempo;b.classList.toggle('an',n);b.setAttribute('aria-pressed',n)});
document.querySelectorAll('#auto button').forEach(b=>{const n=b.dataset.r==s.auto;b.classList.toggle('an',n);b.setAttribute('aria-pressed',n)});
$('tt').textContent=`Eine Runde dauert etwa ${s.tempo} Sekunden.`;if(document.activeElement!=$('spr'))$('spr').value=s.schritte}
document.addEventListener('visibilitychange',hol);hol();
</script></body></html>)HTML";
