#pragma once
#include <Arduino.h>

// ===================== SHARED SOUND ENGINE (/snd.js) =====================
const char SND_JS[] PROGMEM = R"HTML(
var _ac=null;
function ac(){if(!_ac)_ac=new(window.AudioContext||window.webkitAudioContext)();if(_ac.state==='suspended')_ac.resume();return _ac}
function tone(f,s,d,ty,v){var a=ac(),o=a.createOscillator(),g=a.createGain(),t=a.currentTime+s;
 o.type=ty||'sine';o.frequency.setValueAtTime(f,t);g.gain.setValueAtTime(0.0001,t);
 g.gain.exponentialRampToValueAtTime(Math.max(v,0.0002),t+0.015);g.gain.exponentialRampToValueAtTime(0.0001,t+d);
 o.connect(g);g.connect(a.destination);o.start(t);o.stop(t+d+0.05)}
function slide(f1,f2,s,d,ty,v){var a=ac(),o=a.createOscillator(),g=a.createGain(),t=a.currentTime+s;
 o.type=ty||'sine';o.frequency.setValueAtTime(f1,t);o.frequency.exponentialRampToValueAtTime(f2,t+d);
 g.gain.setValueAtTime(v,t);g.gain.exponentialRampToValueAtTime(0.0001,t+d);o.connect(g);g.connect(a.destination);o.start(t);o.stop(t+d+0.05)}
var SND={
 none:function(v){},
 coin:function(v){tone(988,0,.09,'square',v*.5);tone(1319,.09,.35,'square',v*.5)},
 start:function(v){tone(523,0,.12,'triangle',v);tone(659,.1,.12,'triangle',v);tone(784,.2,.25,'triangle',v)},
 done:function(v){tone(523,0,.14,'sine',v);tone(659,.12,.14,'sine',v);tone(784,.24,.14,'sine',v);tone(1047,.36,.4,'sine',v)},
 alarm:function(v){for(var i=0;i<4;i++){tone(880,i*.25,.12,'square',v*.5);tone(660,i*.25+.12,.12,'square',v*.5)}},
 chime:function(v){tone(1175,0,.6,'sine',v);tone(1568,.15,.8,'sine',v*.8)},
 beep:function(v){tone(1000,0,.15,'square',v*.4)},
 cash:function(v){[1200,1500,1800,2200].forEach(function(f,i){tone(f,i*.07,.2,'triangle',v*.7)})},
 laser:function(v){slide(1800,200,0,.35,'sawtooth',v*.4)},
 bell:function(v){tone(660,0,1.2,'sine',v);tone(1320,0,.8,'sine',v*.4);tone(1980,0,.5,'sine',v*.2)}
};
var SND_NAMES=['none','coin','start','done','alarm','chime','beep','cash','laser','bell'];
function playSnd(name,vol,on){if(on===false||!name||name==='none')return;try{(SND[name]||SND.beep)((vol==null?80:vol)/100*.6)}catch(e){}}
)HTML";

// ===================== CUSTOMER PORTAL (http://10.0.0.1/) =====================
const char PORTAL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>PisoWifi_archer</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
:root{--c1:#00e5ff;--c2:#ff2bd6;--c3:#7cff6b;--bg:#070716}
body{margin:0;min-height:100vh;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;color:#eaf0ff;
background:radial-gradient(900px 500px at 15% -10%,#3a1c8f55,transparent),radial-gradient(800px 500px at 100% 10%,#00e5ff2a,transparent),radial-gradient(700px 500px at 50% 120%,#ff2bd633,transparent),var(--bg);
display:flex;justify-content:center;padding:18px 14px 30px}
.wrap{width:100%;max-width:430px}
.brand{text-align:center;margin:6px 0 16px}
.brand h1{margin:0;font-size:26px;letter-spacing:1px;background:linear-gradient(90deg,var(--c1),var(--c2));-webkit-background-clip:text;background-clip:text;color:transparent;font-weight:900}
.brand small{opacity:.6;letter-spacing:3px;font-size:11px}
.card{background:linear-gradient(160deg,#ffffff14,#ffffff06);border:1px solid #ffffff1f;border-radius:24px;padding:20px;backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);box-shadow:0 10px 40px #0008,inset 0 1px 0 #ffffff25}
.ring{position:relative;width:230px;height:230px;margin:4px auto 14px}
.ring svg{transform:rotate(-90deg);width:100%;height:100%}
.ring .bg{stroke:#ffffff14;fill:none;stroke-width:12}
.ring .fg{fill:none;stroke:url(#g);stroke-width:12;stroke-linecap:round;transition:stroke-dashoffset .6s linear;filter:drop-shadow(0 0 8px var(--c1))}
.ring .mid{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center}
.time{font-size:40px;font-weight:800;font-variant-numeric:tabular-nums;text-shadow:0 0 18px #00e5ff88}
.lbl{font-size:12px;letter-spacing:2px;opacity:.65;text-transform:uppercase}
.pill{display:inline-block;padding:5px 12px;border-radius:99px;font-size:12px;font-weight:700;letter-spacing:1px;margin-top:6px}
.on{background:#7cff6b22;color:var(--c3);border:1px solid #7cff6b66}
.off{background:#ff2bd622;color:#ff7be9;border:1px solid #ff2bd666}
.pz{background:#ffd54a22;color:#ffd54a;border:1px solid #ffd54a66}
.btn{width:100%;border:0;border-radius:16px;padding:16px;font-size:17px;font-weight:800;letter-spacing:1px;color:#06101c;cursor:pointer;margin-top:10px;transition:transform .1s,filter .2s}
.btn:active{transform:scale(.97)}
.btn:disabled{filter:grayscale(1) brightness(.6);cursor:not-allowed}
.b1{background:linear-gradient(90deg,var(--c1),#6aa8ff);box-shadow:0 0 24px #00e5ff55}
.b2{background:linear-gradient(90deg,var(--c3),#c6ff6b);box-shadow:0 0 24px #7cff6b44}
.b3{background:linear-gradient(90deg,#ffd54a,#ff9f4a);box-shadow:0 0 24px #ffb84a44}
.b4{background:#ffffff18;color:#fff;border:1px solid #ffffff30}
.row{display:flex;gap:10px}.row .btn{margin-top:10px}
.slot{text-align:center;padding:8px 0}
.coin{width:92px;height:92px;margin:6px auto 10px;border-radius:50%;background:radial-gradient(circle at 30% 30%,#fff3b0,#ffc400 55%,#b27d00);box-shadow:0 0 30px #ffc40088,inset 0 -6px 12px #0006;display:flex;align-items:center;justify-content:center;font-weight:900;font-size:34px;color:#7a5200;animation:spin 1.6s linear infinite}
@keyframes spin{0%{transform:rotateY(0)}100%{transform:rotateY(360deg)}}
.big{font-size:34px;font-weight:900;color:#ffd54a;text-shadow:0 0 16px #ffc40088}
.note{opacity:.7;font-size:13px;margin-top:4px}
.rates{display:grid;grid-template-columns:repeat(5,1fr);gap:6px;margin-top:16px}
.rate{background:#ffffff0d;border:1px solid #ffffff1a;border-radius:12px;padding:8px 2px;text-align:center}
.rate b{display:block;font-size:15px;color:var(--c1)}.rate span{font-size:11px;opacity:.7}
.msg{margin-top:12px;text-align:center;font-size:13px;min-height:18px;color:#ffb3f2}
.hide{display:none!important}
.foot{text-align:center;opacity:.4;font-size:11px;margin-top:14px}
.pulse{animation:pl 1s ease-in-out infinite}@keyframes pl{50%{opacity:.4}}
</style></head><body><div class="wrap">
<div class="brand"><h1>PISO WIFI</h1><small>ARCHER · HIGH SPEED</small></div>
<div class="card">
 <div id="vMain">
  <div class="ring"><svg viewBox="0 0 120 120"><defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#00e5ff"/><stop offset="1" stop-color="#ff2bd6"/></linearGradient></defs>
   <circle class="bg" cx="60" cy="60" r="52"/><circle id="fg" class="fg" cx="60" cy="60" r="52" stroke-dasharray="326.7" stroke-dashoffset="326.7"/></svg>
   <div class="mid"><div class="lbl" id="tl">Time left</div><div class="time" id="tm">00:00:00</div><div id="st" class="pill off">NOT CONNECTED</div></div></div>
  <div id="pauseInfo" class="note" style="text-align:center"></div>
 </div>
 <div id="vSlot" class="slot hide">
  <div class="coin">&#8369;</div>
  <div class="lbl pulse">Insert coin now</div>
  <div class="big" id="sp">&#8369;0</div>
  <div class="note" id="sm">0 min added</div>
  <div class="note" id="sl"></div>
 </div>
 <div id="vBusy" class="note hide" style="text-align:center;padding:10px">Coin slot is being used by another user.<br>Please wait a moment...</div>
 <button id="bIns" class="btn b1" onclick="ins()">&#129689; INSERT COIN</button>
 <button id="bDone" class="btn b2 hide" onclick="done()">&#10003; DONE</button>
 <div class="row"><button id="bPause" class="btn b3 hide" onclick="pz()">&#10074;&#10074; PAUSE</button></div>
 <div class="msg" id="msg"></div>
 <div class="rates" id="rates"></div>
</div>
<div class="foot">PisoWifi_archer &middot; 10.0.0.1</div>
</div>
<script src="/snd.js"></script>
<script>
var $=function(i){return document.getElementById(i)},S={},peak=1,seq=-1,lastWarn=0;
function fmt(s){s=Math.max(0,s|0);var h=Math.floor(s/3600),m=Math.floor(s%3600/60),x=s%60;return[h,m,x].map(function(n){return(n<10?'0':'')+n}).join(':')}
function api(p){return fetch(p,{method:'POST'}).then(function(r){return r.json()}).then(function(j){if(j.msg)msg(j.msg);upd(j);return j}).catch(function(){msg('Connection lost...')})}
function msg(t){$('msg').textContent=t;clearTimeout(msg.t);msg.t=setTimeout(function(){$('msg').textContent=''},4000)}
function ins(){ac();api('/api/insert').then(function(){var sn=S.snd||{};playSnd(sn.ins,sn.vol,sn.on)})}
function done(){ac();api('/api/done')}
function pz(){api(S.paused?'/api/resume':'/api/pause')}
function upd(j){
 if(!j||j.ok===undefined)return;
 var prevOnline=S.online,prevSlot=S.slot&&S.slot.mine;S=j;var sn=j.snd||{};
 if(seq===-1)seq=j.coinSeq;
 if(j.coinSeq!==seq){seq=j.coinSeq;playSnd(sn.coin,sn.vol,sn.on)}
 if(prevSlot&&!j.slot.mine&&j.online&&!prevOnline)playSnd(sn.done,sn.vol,sn.on);
 if(prevOnline&&!j.online&&!j.paused)playSnd(sn.end,sn.vol,sn.on);
 var mine=j.slot.mine,busy=j.slot.active&&!mine;
 $('vSlot').classList.toggle('hide',!mine);$('vMain').classList.toggle('hide',mine);
 $('vBusy').classList.toggle('hide',!busy);
 $('bIns').classList.toggle('hide',mine);$('bDone').classList.toggle('hide',!mine);
 $('bIns').disabled=busy;$('bIns').innerHTML=j.online?'&#129689; ADD MORE TIME':'&#129689; INSERT COIN';
 $('bPause').classList.toggle('hide',!(j.online||j.paused)||mine);
 $('bPause').innerHTML=j.paused?'&#9654; RESUME':'&#10074;&#10074; PAUSE ('+j.pauses+' left)';
 $('bPause').disabled=!j.paused&&j.pauses<=0;
 $('sp').innerHTML='&#8369;'+j.slot.pesos;$('sm').textContent=Math.floor(j.secs/60)+' min credit';
 $('sl').textContent='Auto-close in '+j.slot.left+'s';
 var t=j.secs;if(t>peak||!j.online&&!j.paused)peak=Math.max(t,1);
 $('tm').textContent=fmt(t);
 $('fg').style.strokeDashoffset=326.7*(1-(t/peak));
 var st=$('st');
 if(j.paused){st.className='pill pz';st.textContent='PAUSED'}
 else if(j.online){st.className='pill on';st.textContent='CONNECTED'}
 else{st.className='pill off';st.textContent=t>0?'PRESS DONE':'NOT CONNECTED'}
 $('tl').textContent=j.online||j.paused?'Time left':'Credit';
 $('pauseInfo').textContent=(j.online||j.paused)?'Pauses left: '+j.pauses+' / '+j.pmax:'';
 if(j.online&&t<=60&&t>0&&Date.now()-lastWarn>30000){lastWarn=Date.now();playSnd('beep',sn.vol,sn.on)}
 if(!$('rates').innerHTML&&j.rates){var v=[1,5,10,15,20],h='';for(var i=0;i<5;i++)h+='<div class="rate"><b>&#8369;'+v[i]+'</b><span>'+j.rates[i]+' min</span></div>';$('rates').innerHTML=h}
}
function poll(){fetch('/api/state').then(function(r){return r.json()}).then(upd).catch(function(){})}
poll();setInterval(poll,700);
</script></body></html>)HTML";

// ===================== ADMIN PAGE (/admin) =====================
const char ADMIN_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Piso WiFi Admin</title>
<style>
*{box-sizing:border-box}
:root{--c1:#00e5ff;--c2:#ff2bd6;--bg:#070716}
body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;color:#eaf0ff;background:radial-gradient(900px 500px at 10% -10%,#3a1c8f55,transparent),radial-gradient(800px 500px at 100% 0,#00e5ff22,transparent),var(--bg);padding:16px;min-height:100vh}
.w{max-width:760px;margin:0 auto}
h1{margin:6px 0 2px;font-size:24px;background:linear-gradient(90deg,var(--c1),var(--c2));-webkit-background-clip:text;background-clip:text;color:transparent;font-weight:900}
h2{font-size:13px;letter-spacing:2px;text-transform:uppercase;color:var(--c1);margin:0 0 12px}
.card{background:linear-gradient(160deg,#ffffff14,#ffffff06);border:1px solid #ffffff1f;border-radius:18px;padding:16px;margin-top:14px;box-shadow:0 8px 30px #0007}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px}
label{display:block;font-size:12px;opacity:.7;margin-bottom:4px}
input,select{width:100%;padding:11px 12px;border-radius:10px;border:1px solid #ffffff25;background:#0b0b22;color:#fff;font-size:15px}
input:focus,select:focus{outline:2px solid var(--c1);border-color:transparent}
.btn{border:0;border-radius:12px;padding:12px 16px;font-weight:800;color:#06101c;background:linear-gradient(90deg,var(--c1),#6aa8ff);cursor:pointer;font-size:14px}
.btn.s{padding:7px 10px;font-size:12px;border-radius:9px}
.btn.g{background:#ffffff18;color:#fff;border:1px solid #ffffff30}
.btn.r{background:linear-gradient(90deg,#ff2bd6,#ff6a6a);color:#fff}
.btn.y{background:linear-gradient(90deg,#ffd54a,#ff9f4a)}
.stat{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:10px}
.s1{background:#ffffff0d;border:1px solid #ffffff1a;border-radius:12px;padding:10px}.s1 b{display:block;font-size:18px;margin-top:2px}.s1 span{font-size:11px;opacity:.6;text-transform:uppercase;letter-spacing:1px}
.row{display:flex;gap:8px;align-items:end}.row>*{flex:1}.row .btn{flex:0 0 auto}
table{width:100%;border-collapse:collapse;font-size:13px}td,th{padding:7px 4px;text-align:left;border-bottom:1px solid #ffffff14}
.dot{display:inline-block;width:12px;height:12px;border-radius:50%;background:#333;margin-right:4px;vertical-align:middle}.dot.on{background:#7cff6b;box-shadow:0 0 10px #7cff6b}
.hide{display:none!important}.ok{color:#7cff6b}.bad{color:#ff7be9}
#login{max-width:340px;margin:12vh auto}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:#111a;border:1px solid #fff3;padding:10px 18px;border-radius:99px;backdrop-filter:blur(8px);display:none}
</style></head><body><div class="w">
<div id="login" class="card"><h1>ADMIN</h1><p style="opacity:.6;margin-top:0">Piso WiFi control panel</p>y
<label>Password</label><input id="lp" type="password" onkeydown="if(event.key==='Enter')lg()"><br><br><button class="btn" style="width:100%" onclick="lg()">LOGIN</button><div id="le" class="bad" style="margin-top:8px"></div></div>

<div id="app" class="hide">
<h1>PISO WIFI ADMIN</h1><div style="opacity:.6;font-size:13px">PisoWifi_archer control panel</div>

<div class="card"><h2>Status</h2><div class="stat" id="stat"></div>
<div style="margin-top:12px;font-size:13px">Coin pins: <span id="pins"></span> <span style="opacity:.5">(lit = coin contact closed)</span></div></div>

<div class="card"><h2>Active users</h2><table><thead><tr><th>IP</th><th>Time left</th><th>State</th><th>Pauses</th><th></th></tr></thead><tbody id="sess"></tbody></table></div>

<div class="card"><h2>Coin timer (minutes per coin)</h2>
<div class="grid" id="mins"></div>
<div class="grid" style="margin-top:12px">
<div><label>Max pauses (each coin adds 1 pause)</label><input id="pmax" type="number" min="0" max="50"></div>
<div><label>Coin slot auto-close (seconds)</label><input id="slotTo" type="number" min="10" max="600"></div></div></div>

<div class="card"><h2>Sound effects</h2>
<div class="grid">
<div><label>Press "Insert Coin"</label><div class="row"><select id="sIns"></select><button class="btn s g" onclick="tst('sIns')">&#9654;</button></div></div>
<div><label>Coin dropped</label><div class="row"><select id="sCoin"></select><button class="btn s g" onclick="tst('sCoin')">&#9654;</button></div></div>
<div><label>Press "Done"</label><div class="row"><select id="sDone"></select><button class="btn s g" onclick="tst('sDone')">&#9654;</button></div></div>
<div><label>Time finished</label><div class="row"><select id="sEnd"></select><button class="btn s g" onclick="tst('sEnd')">&#9654;</button></div></div>
<div><label>Volume (%)</label><input id="vol" type="number" min="0" max="100"></div>
<div><label>Sounds</label><select id="sndOn"><option value="1">Enabled</option><option value="0">Disabled</option></select></div>
</div></div>

<div class="card"><h2>Hotspot (what customers see)</h2>
<div class="grid"><div><label>WiFi name</label><input id="apSsid" maxlength="31"></div>
<div><label>Password (empty = open, or 8+ chars)</label><input id="apPass" maxlength="63"></div></div></div>

<div class="card"><h2>Internet source (router the ESP32 joins)</h2>
<div class="grid"><div><label>WiFi #1 name</label><input id="u1s"></div><div><label>WiFi #1 password</label><input id="u1p"></div>
<div><label>WiFi #2 name</label><input id="u2s"></div><div><label>WiFi #2 password</label><input id="u2p"></div></div></div>

<div class="card"><h2>Admin password</h2><div class="grid"><div><label>New admin password</label><input id="adminPass"></div></div></div>

<div class="card"><h2>Test without coin hardware</h2><div style="font-size:12px;opacity:.6;margin-bottom:8px">A customer must press INSERT COIN first, then tap a button here.</div>
<div class="row" style="flex-wrap:wrap"><button class="btn g" onclick="sim(0)">+ &#8369;1</button><button class="btn g" onclick="sim(1)">+ &#8369;5</button><button class="btn g" onclick="sim(2)">+ &#8369;10</button><button class="btn g" onclick="sim(3)">+ &#8369;15</button><button class="btn g" onclick="sim(4)">+ &#8369;20</button></div></div>

<div style="display:flex;gap:10px;margin:18px 0 30px"><button class="btn" style="flex:1;padding:15px" onclick="save()">SAVE SETTINGS</button><button class="btn r" onclick="if(confirm('Reboot device?'))post('/api/admin/reboot')">REBOOT</button></div>
</div><div id="toast"></div></div>
<script src="/snd.js"></script>
<script>
var $=function(i){return document.getElementById(i)},PW=sessionStorage.getItem('pw')||'',C={};
function toast(t){var e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(toast.t);toast.t=setTimeout(function(){e.style.display='none'},2600)}
function post(p,body){return fetch(p,{method:'POST',headers:{'X-Pass':PW,'Content-Type':'application/x-www-form-urlencoded'},body:body||''}).then(function(r){if(r.status===401){logout();throw 0}return r.json()})}
function get(p){return fetch(p,{headers:{'X-Pass':PW}}).then(function(r){if(r.status===401){logout();throw 0}return r.json()})}
function logout(){sessionStorage.removeItem('pw');$('app').classList.add('hide');$('login').classList.remove('hide')}
function lg(){PW=$('lp').value;get('/api/admin/get').then(function(c){sessionStorage.setItem('pw',PW);init(c)}).catch(function(){$('le').textContent='Wrong password'})}
function opts(id){var h='';SND_NAMES.forEach(function(n){h+='<option>'+n+'</option>'});$(id).innerHTML=h}
function init(c){C=c;$('login').classList.add('hide');$('app').classList.remove('hide');
 ['sIns','sCoin','sDone','sEnd'].forEach(opts);
 var m='';[1,5,10,15,20].forEach(function(v,i){m+='<div><label>&#8369;'+v+' coin</label><input id="m'+i+'" type="number" min="1" max="1440"></div>'});$('mins').innerHTML=m;
 for(var i=0;i<5;i++)$('m'+i).value=c.mins[i];
 ['pmax','slotTo','vol','apSsid','apPass','u1s','u1p','u2s','u2p','adminPass','sIns','sCoin','sDone','sEnd'].forEach(function(k){$(k).value=c[k]});
 $('sndOn').value=c.sndOn?'1':'0';
 st();setInterval(st,2000)}
function tst(id){playSnd($(id).value,+$('vol').value,true)}
function fm(s){s=Math.max(0,s|0);var h=Math.floor(s/3600),m=Math.floor(s%3600/60),x=s%60;return(h?h+'h ':'')+m+'m '+x+'s'}
function st(){get('/api/admin/status').then(function(s){
 $('stat').innerHTML=[['Upstream',s.sta?'<span class=ok>'+s.ssid+'</span>':'<span class=bad>'+s.staState+'</span>'],['Upstream IP',s.sta?s.staIp:'-'],['Signal',s.sta?s.rssi+' dBm':'-'],['Clients',s.clients],['Total coins','&#8369;'+s.total],['Slot',s.slot?'IN USE '+s.slotIp:'free'],['Uptime',fm(s.up)],['Free RAM',(s.heap/1024|0)+' KB']].map(function(a){return'<div class="s1"><span>'+a[0]+'</span><b>'+a[1]+'</b></div>'}).join('');
 $('pins').innerHTML=s.pins.map(function(p,i){return'<span class="dot '+(p?'on':'')+'"></span>&#8369;'+[1,5,10,15,20][i]+' '}).join(' ');
 $('sess').innerHTML=s.sess.length?s.sess.map(function(x){return'<tr><td>'+x.ip+'</td><td>'+fm(x.secs)+'</td><td>'+(x.paused?'paused':x.online?'online':'waiting')+'</td><td>'+x.pauses+'</td><td><button class="btn s g" onclick="adj(\''+x.ip+'\',5)">+5m</button> <button class="btn s r" onclick="adj(\''+x.ip+'\',0)">Kick</button></td></tr>'}).join(''):'<tr><td colspan=5 style="opacity:.5">No users</
