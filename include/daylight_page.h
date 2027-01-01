// File: include/daylight_page.h
//
// Configuration page for the daylight gate. Served by the Hyperk web server on
// port 80 as /daylight.html and, as a fallback, on port 8080.
// Uses the same Pico CSS stylesheet as the main Hyperk GUI (loaded from port 80),
// so the page looks like part of the regular interface.
//
// DAYLIGHT_SHELL_HTML is what the stock pages (Home, Settings, Stats) are wrapped
// in: it fetches the untouched stock page and adds the Daylight entry to its menu.

#pragma once
#include <Arduino.h>

#ifndef APP_VERSION
    #define APP_VERSION "unknown"
#endif
#ifndef HYPERK_DAYLIGHT_BUILD
    #define HYPERK_DAYLIGHT_BUILD "dev"
#endif

static const char DAYLIGHT_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Daylight - Hyperk</title>
<link id="app-favicon" rel="icon" href="data:,">
<script>
(function(){
  var l=document.createElement('link');
  l.rel='stylesheet';
  l.href=(location.port==='8080'?location.protocol+'//'+location.hostname:'')+'/css/hyperk.css';
  l.onload=function(){
    var icon=getComputedStyle(document.documentElement).getPropertyValue('--app-icon').match(/data:[^")]+/);
    if(icon) document.getElementById('app-favicon').href=icon[0];
  };
  document.head.appendChild(l);
})();
</script>
<style>
.badge{display:inline-block;padding:.1em .7em;border-radius:1em;font-weight:600;font-size:.9em;
  border:1px solid currentColor;background:transparent}
.b-night{color:var(--pico-primary,#0172ad)}
.b-day{color:#eab308}
.b-unknown{color:var(--pico-muted-color,#7b8495)}
.b-on{color:#43a047}
.b-off{color:var(--pico-muted-color,#7b8495)}
#results{margin:0;padding:0;list-style:none}
#results li{padding:.4em .6em;cursor:pointer;border-radius:.3em}
#results li:hover{background:var(--pico-secondary-background,#ddd);color:var(--pico-secondary-inverse,#000)}
.muted{opacity:.75}
#preview{display:block;margin-top:.5em}
dl.kv{display:grid;grid-template-columns:max-content 1fr;gap:.2em 1em;margin:0}
dl.kv dt{font-weight:600;margin:0}dl.kv dd{margin:0}
main.container{max-width:48rem}
@media (max-width:640px){#verTag{display:none}}
</style>
</head>
<body>
<nav class="container-fluid">
  <ul>
    <li style="display:flex;align-items:center">
      <span class="logo-h"></span><strong class="yperk">y<span class="perk">perk</span></strong>
      <small id="verTag" class="muted" style="margin-left:.6rem;white-space:nowrap">Daylight )HTML" APP_VERSION " / " HYPERK_DAYLIGHT_BUILD R"HTML(</small>
    </li>
  </ul>
  <ul>
    <li><a id="navHome" href="/">Home</a></li>
    <li><a id="navSettings" href="/">Settings</a></li>
    <li><a id="navStats" href="/">Stats</a></li>
    <li><a href="#" aria-current="page">Daylight</a></li>
  </ul>
</nav>

<main class="container">

<article>
  <header><strong>Status</strong></header>
  <dl class="kv">
    <dt>Outside</dt><dd><span id="stState" class="badge b-unknown">unknown</span></dd>
    <dt>LED stream</dt><dd><span id="stGate" class="badge b-unknown">-</span> <small id="stReason" class="muted"></small></dd>
    <dt>Next sunrise</dt><dd id="stRise">-</dd>
    <dt>Next sunset</dt><dd id="stSet">-</dd>
    <dt id="stChangeLabel" hidden>Next change</dt><dd id="stChange" hidden>-</dd>
  </dl>
  <footer>
    <div role="group">
      <button id="ovAuto" class="outline" onclick="setOverride('auto')">Automatic</button>
      <button id="ovAllow" class="outline" onclick="setOverride('allow')">Always allow</button>
      <button id="ovBlock" class="outline" onclick="setOverride('block')">Always block</button>
    </div>
    <small class="muted">Override is stored on the device and survives a reboot.</small>
  </footer>
</article>

<article>
  <header><strong>Rules</strong></header>
  <label><input id="enabled" type="checkbox" role="switch"> Enable daylight control (LEDs stay off while it is light outside)</label>
  <label>It is "dark" when the sun is below
    <select id="altitude" onchange="preview()">
      <option value="-0.833">the horizon (sunset / sunrise)</option>
      <option value="-6">civil twilight, 6&deg; below the horizon (recommended)</option>
      <option value="-12">nautical twilight, 12&deg; below the horizon</option>
      <option value="-18">astronomical twilight, 18&deg; below the horizon</option>
    </select>
  </label>
  <div class="grid">
    <label>Evening: switch on later by
      <input id="setOffset" type="number" step="1" min="-360" max="360" value="0" oninput="preview()"></label>
    <label>Morning: switch off later by
      <input id="riseOffset" type="number" step="1" min="-360" max="360" value="0" oninput="preview()"></label>
  </div>
  <small class="muted">Minutes. Negative values shift the other way.</small>
  <footer>
    <button type="button" id="rulesBtn" onclick="saveRules()">Save rules</button>
    <small id="rulesMsg" class="muted"></small>
  </footer>
</article>

<article>
  <header><strong>Location</strong></header>
  <label>Search a place
    <fieldset role="group">
      <input id="search" type="text" placeholder="e.g. Munich, Germany" autocomplete="off">
      <button type="button" onclick="doSearch()">Search</button>
    </fieldset>
  </label>
  <ul id="results"></ul>
  <small id="searchMsg" class="muted"></small>

  <input id="lat" type="hidden"><input id="lon" type="hidden">
  <label>Selected place<input id="label" type="text" readonly placeholder="none yet, search above"></label>
  <small id="preview" class="muted"></small>
  <footer>
    <button type="button" id="locBtn" onclick="saveLocation()">Save location</button>
    <small id="locMsg" class="muted"></small>
  </footer>
</article>

<article>
  <header><strong>Time server</strong></header>
  <p class="muted"><small>The device reads the clock from the network. Leave this as it is unless your network blocks the public time servers.</small></p>
  <label>NTP server<input id="ntp" type="text" maxlength="46" placeholder="pool.ntp.org"></label>
  <footer>
    <button type="button" id="ntpBtn" class="secondary" onclick="saveTimeServer()">Save time server</button>
    <small id="ntpMsg" class="muted"></small>
  </footer>
</article>

<article>
  <header><strong>Menu</strong></header>
  <label><input id="menu" type="checkbox" role="switch"> Show Daylight in the menu of Home, Settings and Stats (experimental)</label>
  <p class="muted"><small>The device restarts when you change this. If a page still shows the old menu afterwards, reload it once. Should it not run properly with the menu entry, it switches the entry off again by itself within one or two restarts.</small></p>
  <p id="menuCrash" hidden><small><strong>The menu entry was switched off automatically</strong> because the device did not run properly with it. Please pass this line on: <code id="menuCrashText"></code></small></p>
  <footer>
    <button type="button" id="menuBtn" class="secondary" onclick="saveMenu()">Save</button>
    <small id="menuMsg" class="muted"></small>
  </footer>
</article>

<article>
  <header><strong>Firmware update</strong></header>
  <div id="otaBox" hidden>
    <dl class="kv">
      <dt>Running</dt><dd id="otaRunning">-</dd>
      <dt>Board</dt><dd id="otaBoard">-</dd>
    </dl>
    <p class="muted" style="margin-top:.8rem"><small>Installs the newest release of this fork, with the file made for this board. The update on the Settings page installs the upstream firmware instead, which has no daylight control.</small></p>
    <button type="button" id="otaCheckBtn" onclick="checkUpdate()">Check</button>
    <button type="button" id="otaInstallBtn" onclick="installUpdate()" style="display:none">Install Update</button>
    <progress id="otaProgress" value="0" max="100" style="display:none"></progress>
    <small id="otaMsg" class="muted" style="display:block;margin-top:.5em"></small>
    <hr>
  </div>
  <p class="muted"><small>Or upload a firmware file yourself, for example <code>OTA_Hyperk_0.0.6_esp8266.bin</code> from the release page.</small></p>
  <input id="fwFile" type="file" accept=".bin">
  <button type="button" id="fwBtn" class="secondary" onclick="uploadFirmware()">Upload and flash</button>
  <progress id="fwProgress" value="0" max="100" style="display:none"></progress>
  <small id="fwMsg" class="muted" style="display:block;margin-top:.5em">Do not switch off the device during the update.</small>
</article>

</main>

<script>
var $=function(id){return document.getElementById(id);};

// Normally everything is on port 80: this page, its API and the stock pages.
// Port 8080 is the fallback. The page can be opened there directly, and if the
// API does not answer on port 80 the page switches over to 8080 by itself.
var ON_FALLBACK=(location.port==='8080');
var FALLBACK=location.protocol+'//'+location.hostname+':8080';
var API='';
var cfg=null;
// the stock pages are on the same address, except when this page was opened on the fallback port
var mainGui=ON_FALLBACK?(location.protocol+'//'+location.hostname+'/'):'/';
// The stock pages tell the browser to keep them for a year. With the menu entry
// on, the same page must come with the extra entry, so it gets an address of its
// own ("m") that the browser has never stored without it.
function setNav(menuOn){
  var q=menuOn?'?m=1':'';
  $('navHome').href=mainGui+'index.html'+q;
  $('navSettings').href=mainGui+'settings.html'+q;
  $('navStats').href=mainGui+'stats.html'+q;
}
setNav(false);

// After the entry was switched on or off, the browser may still hold the pages
// the other way round, and it would show them without asking the device. Fetch
// the usual addresses once more so the stored copies match what the device
// serves now. Done once per change, remembered in this browser.
function syncStockPages(s){
  if(ON_FALLBACK||API) return;
  var now=s.menuActive?'on':'off', key='hyperkDaylightMenu', before=null;
  try{ before=localStorage.getItem(key); }catch(e){ return; }
  if(before===now) return;
  try{ localStorage.setItem(key,now); }catch(e){}
  if(before===null&&now==='off') return;
  var list=['/'];
  ['index','settings','stats'].forEach(function(p){
    ['','?v='+encodeURIComponent(s.fw||''),'?m=1','?d=1'].forEach(function(q){ list.push('/'+p+'.html'+q); });
  });
  (function next(){
    var u=list.shift(); if(!u) return;
    fetch(u,{cache:'reload'}).catch(function(){}).then(next);
  })();
}
var navSet=false;

function findApi(){
  if(ON_FALLBACK) return Promise.resolve();
  return fetch('/api/ping',{cache:'no-store'})
    .then(function(r){ return r.ok?r.text():''; })
    .then(function(t){ if(t!=='ok') API=FALLBACK; })
    .catch(function(){ API=FALLBACK; });
}

function fmt(epoch){ if(!epoch) return '-'; return new Date(epoch*1000).toLocaleString('en-GB',{weekday:'short',hour:'2-digit',minute:'2-digit',hour12:false}); }

var lastStatus=null;

function render(s){
  lastStatus=s; if(window.showRunning) showRunning();
  showCrash(s);
  if(!navSet){ navSet=true; setNav(!!s.menuActive&&!ON_FALLBACK); syncStockPages(s); }
  var st=$('stState'); st.className='badge';
  if(s.state==='day'||s.state==='polarDay'){st.classList.add('b-day');st.textContent=(s.state==='polarDay'?'polar day':'daylight');}
  else if(s.state==='night'||s.state==='polarNight'){st.classList.add('b-night');st.textContent=(s.state==='polarNight'?'polar night':'dark');}
  else {st.classList.add('b-unknown');st.textContent='unknown';}
  var g=$('stGate'); g.className='badge '+(s.blocked?'b-off':'b-on'); g.textContent=s.blocked?'blocked (LEDs off)':'allowed';
  // only say something when the rule is not simply doing its job
  var notes={disabled:'switched off',override:'manual override',noLocation:'no location set',noTime:'waiting for the time from the network'};
  $('stReason').textContent=notes[s.reason]||'';
  $('stRise').textContent=fmt(s.sunrise); $('stSet').textContent=fmt(s.sunset);
  var shifted=s.nextChange&&s.nextChange!==s.sunrise&&s.nextChange!==s.sunset;
  $('stChangeLabel').hidden=!shifted; $('stChange').hidden=!shifted;
  $('stChange').textContent=fmt(s.nextChange);
  ['Auto','Allow','Block'].forEach(function(n){var b=$('ov'+n); var active=(s.config.override===n.toLowerCase()); b.className=active?'':'outline';});
}

function fillForm(c){
  $('enabled').checked=!!c.enabled;
  $('lat').value=(c.lat===null||c.lat===undefined)?'':c.lat;
  $('lon').value=(c.lon===null||c.lon===undefined)?'':c.lon;
  $('label').value=c.label||'';
  var alt=String(c.altitude); var sel=$('altitude'); var found=false;
  for(var i=0;i<sel.options.length;i++){ if(Math.abs(parseFloat(sel.options[i].value)-c.altitude)<0.01){sel.selectedIndex=i;found=true;break;} }
  if(!found){ var o=document.createElement('option'); o.value=alt; o.textContent=alt+'° (custom)'; sel.appendChild(o); sel.value=alt; }
  $('setOffset').value=c.setOffset; $('riseOffset').value=c.riseOffset; $('ntp').value=c.ntp||'';
  $('menu').checked=!!c.menu;
}

function fetchStatus(q){
  return fetch(q||(API+'/api/daylight'),{cache:'no-store'}).then(function(r){
    if(!r.ok) throw new Error('HTTP '+r.status);
    return r.text();
  }).then(function(t){
    if(!t) throw new Error('empty answer');
    try { return JSON.parse(t); } catch(e){ throw new Error('bad answer: '+t.slice(0,60)); }
  });
}

function refresh(initial,attempt){
  attempt=attempt||1;
  fetchStatus().then(function(s){
    try { render(s); } catch(e){ $('stReason').textContent='display error: '+e.message; }
    if(initial||!cfg){ cfg=s.config; fillForm(cfg); preview(); }
  }).catch(function(err){
    if(attempt<4){ setTimeout(function(){ refresh(initial,attempt+1); },800); return; }
    $('stReason').textContent='no answer from the device ('+err.message+')';
  });
}

function post(body,msgEl,okText){
  var form=new URLSearchParams();
  for(var k in body){ if(body[k]!==undefined&&body[k]!==null) form.append(k,body[k]); }
  return fetch(API+'/api/daylight',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:form.toString()})
    .then(function(r){return r.json();})
    .then(function(j){
      if(j.ok){ if(msgEl) msgEl.textContent=okText; setTimeout(function(){refresh(true);},600); }
      else { if(msgEl) msgEl.textContent='Error: '+(j.error||'rejected'); }
    })
    .catch(function(){ if(msgEl) msgEl.textContent='Error: device not reachable'; });
}

function saveRules(){
  if($('enabled').checked && !$('lat').value){
    $('rulesMsg').textContent='Please pick a place in the location card first.';
    return;
  }
  $('rulesMsg').textContent='Saving...';
  post({enabled:$('enabled').checked, altitude:$('altitude').value,
        setOffset:$('setOffset').value||'0', riseOffset:$('riseOffset').value||'0'},
       $('rulesMsg'),'Saved.');
}

function saveLocation(){
  var lat=parseFloat($('lat').value), lon=parseFloat($('lon').value);
  if(isNaN(lat)||isNaN(lon)||!$('label').value.trim()){
    $('locMsg').textContent='Please search a place and pick it from the list.';
    return;
  }
  $('locMsg').textContent='Saving...';
  post({lat:lat, lon:lon, label:$('label').value}, $('locMsg'),'Saved.');
}

function saveTimeServer(){
  $('ntpMsg').textContent='Saving...';
  post({ntp:$('ntp').value||'pool.ntp.org'}, $('ntpMsg'),'Saved.');
}

function saveMenu(){
  $('menuMsg').textContent='Saving...';
  post({menu:$('menu').checked}, $('menuMsg'),'Saved. The device restarts, this page reloads in 20 seconds.')
    .then(function(){ if(/^Saved/.test($('menuMsg').textContent)) setTimeout(function(){ location.reload(); },20000); });
}

var crashShown=false;
function showCrash(s){
  if(!s.crash){ $('menuCrash').hidden=true; crashShown=false; return; }
  if(crashShown) return;
  crashShown=true;
  fetch(API+'/api/daylight_crash',{cache:'no-store'}).then(function(r){ return r.text(); })
    .then(function(t){ $('menuCrashText').textContent=t; $('menuCrash').hidden=false; })
    .catch(function(){ crashShown=false; });
}

function setOverride(mode){ post({override:mode},$('stReason'),'Override set.'); }

var previewTimer=null;
function preview(){
  clearTimeout(previewTimer);
  previewTimer=setTimeout(function(){
    var lat=parseFloat($('lat').value), lon=parseFloat($('lon').value);
    if(isNaN(lat)||isNaN(lon)){ $('preview').textContent=''; return; }
    var q=API+'/api/daylight?lat='+lat+'&lon='+lon+'&altitude='+$('altitude').value+'&setOffset='+($('setOffset').value||0)+'&riseOffset='+($('riseOffset').value||0);
    fetchStatus(q).then(function(s){
      if(!s.timeSynced){ $('preview').textContent='Preview available once the device time is synchronized.'; return; }
      var txt='For this location: next sunrise '+fmt(s.sunrise)+', next sunset '+fmt(s.sunset)+'. Right now it is '+(s.blocked?'light (LEDs would be off)':'dark (LEDs allowed)')+'.';
      if(s.state==='polarDay') txt='Polar day at this location - LEDs would stay off all day.';
      if(s.state==='polarNight') txt='Polar night at this location - LEDs allowed all day.';
      $('preview').textContent=txt;
    }).catch(function(){});
  },400);
}

function setLocation(lat,lon,name){
  $('lat').value=Math.round(lat*1e6)/1e6;
  $('lon').value=Math.round(lon*1e6)/1e6;
  $('label').value=name;
  preview();
}

function doSearch(){
  var q=$('search').value.trim(); var list=$('results'); list.innerHTML=''; 
  if(!q){ $('searchMsg').textContent='Enter a place name.'; return; }
  $('searchMsg').textContent='Searching...';
  fetch('https://geocoding-api.open-meteo.com/v1/search?name='+encodeURIComponent(q)+'&count=6&language=de&format=json')
    .then(function(r){return r.json();})
    .then(function(j){
      var res=j.results||[];
      if(!res.length){ $('searchMsg').textContent='No results.'; return; }
      $('searchMsg').textContent='Click a result to use it:';
      res.forEach(function(r){
        var li=document.createElement('li');
        var parts=[r.name];
        if(r.admin1&&r.admin1!==r.name) parts.push(r.admin1);
        if(r.country&&r.country!==r.name) parts.push(r.country);
        li.textContent=parts.join(', ')+'  ('+r.latitude.toFixed(4)+', '+r.longitude.toFixed(4)+')';
        li.onclick=function(){ setLocation(r.latitude,r.longitude,parts.join(', ')); list.innerHTML=''; $('searchMsg').textContent='Location set - remember to save.'; };
        list.appendChild(li);
      });
    })
    .catch(function(){ $('searchMsg').textContent='Search unavailable. This browser needs internet access to look up a place.'; });
}
$('search').addEventListener('keydown',function(e){ if(e.key==='Enter'){ e.preventDefault(); doSearch(); } });

// A device that is busy showing the TV picture cannot take a firmware upload as
// well. Ask it to drop the LED stream first and give it a moment to settle.
function pauseStream(seconds){
  return fetch(API+'/api/daylight_pause',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'seconds='+seconds})
    .catch(function(){})
    .then(function(){ return new Promise(function(done){ setTimeout(done,seconds?2500:0); }); });
}

function uploadFirmware(){
  var f=$('fwFile').files[0];
  if(!f){ $('fwMsg').textContent='Please choose a .bin file first.'; return; }
  if(!/\.bin$/i.test(f.name)){ $('fwMsg').textContent='This is not a .bin firmware file.'; return; }
  var bar=$('fwProgress'); bar.style.display='block'; bar.value=0;
  $('fwBtn').disabled=true;
  $('fwMsg').textContent='Pausing the LEDs for the update...';
  pauseStream(240).then(function(){
    $('fwMsg').textContent='Uploading '+f.name+' ('+Math.round(f.size/1024)+' kB). Do not switch off the device.';
    var fd=new FormData(); fd.append('update',f,f.name);
    var x=new XMLHttpRequest();
    x.open('POST',API+'/api/daylight_update',true);
    x.upload.onprogress=function(e){ if(e.lengthComputable){ bar.value=Math.round(e.loaded/e.total*100); } };
    x.onload=function(){
      $('fwBtn').disabled=false;
      if(x.status===200){ $('fwMsg').textContent='Done. The device is rebooting, reload this page in about 30 seconds.'; }
      else { pauseStream(0); bar.style.display='none'; $('fwMsg').textContent='Failed: '+(x.responseText||x.status)+'. The device keeps its current firmware.'; }
    };
    x.onerror=function(){ pauseStream(0); $('fwBtn').disabled=false; bar.style.display='none'; $('fwMsg').textContent='Connection lost during upload. The device keeps its current firmware.'; };
    x.send(fd);
  });
}

// ---- Update from the releases of this fork ---------------------------------
// The release workflow puts the OTA files and latest.json on the "firmware"
// branch. raw.githubusercontent.com allows a web page to read them, which the
// release download links do not.
// Test builds ("-test" in the name) have a branch of their own, so that they
// follow each other and a regular device never picks one up.
function fwBase(){
  var test=/-test/.test((lastStatus&&lastStatus.build)||'');
  return 'https://raw.githubusercontent.com/isibizi/Hyperk/'+(test?'firmware-test':'firmware')+'/';
}
var device=null, otaFile=null, otaTag='';

function tagNumber(t){ var m=/(\d+)\s*$/.exec(t||''); return m?parseInt(m[1],10):null; }

function setupOta(){
  // The board name and the upload address belong to the stock interface, which
  // only answers on port 80. That works whether or not the menu entry is on.
  if(ON_FALLBACK) return;
  fetch('/api/get_current_config',{cache:'no-store'})
    .then(function(r){ if(!r.ok) throw new Error(); return r.json(); })
    .then(function(j){
      var c=j.config||j;
      if(!c.board) return;
      device=c;
      $('otaBoard').textContent=(c.architecture||c.board)+' ('+String(c.board).toLowerCase()+')';
      showRunning();
      $('otaBox').hidden=false;
    })
    .catch(function(){});
}

function showRunning(){
  if(!device) return;
  var build=lastStatus&&lastStatus.build;
  $('otaRunning').textContent=(device.version||'?')+(build?' / '+build:'');
}

function checkUpdate(){
  var msg=$('otaMsg'), btn=$('otaInstallBtn');
  btn.style.display='none'; otaFile=null;
  msg.textContent='Checking...';
  fetch(fwBase()+'latest.json?t='+Date.now(),{cache:'no-store'})
    .then(function(r){ if(!r.ok) throw new Error('HTTP '+r.status); return r.json(); })
    .then(function(m){
      var suffix='_'+String(device.board).toLowerCase()+'.bin';
      var f=(m.files||[]).filter(function(x){ return x.name.indexOf('OTA_')===0 && x.name.toLowerCase().slice(-suffix.length)===suffix; })[0];
      if(!f){ msg.textContent='Release '+m.tag+' has no firmware for this board ('+suffix.slice(1)+').'; return; }
      var mine=tagNumber(lastStatus&&lastStatus.build), theirs=tagNumber(m.tag);
      if(mine!==null&&theirs!==null&&mine===theirs){ msg.textContent='Up to date ('+m.tag+').'; return; }
      otaFile=f; otaTag=m.tag;
      var older=(mine!==null&&theirs!==null&&theirs<mine);
      msg.textContent=older?('Available: '+m.tag+'. Warning: this is older than the running version.'):('New update available: '+m.tag);
      btn.textContent=older?'Downgrade Firmware':'Install Update';
      btn.style.display='';
    })
    .catch(function(e){ msg.textContent='Could not read the release list ('+e.message+'). This browser needs internet access.'; });
}

function installUpdate(){
  if(!otaFile) return;
  if(!confirm('Install '+otaTag+' ('+otaFile.name+') on this device?')) return;
  var msg=$('otaMsg'), bar=$('otaProgress'), f=otaFile;
  function fail(text){ pauseStream(0); bar.style.display='none'; $('otaCheckBtn').disabled=false; $('otaInstallBtn').style.display=''; msg.textContent=text+' The device keeps its current firmware.'; }
  $('otaCheckBtn').disabled=true; $('otaInstallBtn').style.display='none';
  msg.textContent='Downloading '+f.name+'...';
  fetch(fwBase()+encodeURIComponent(f.name)+'?t='+Date.now(),{cache:'no-store'})
    .then(function(r){ if(!r.ok) throw new Error('HTTP '+r.status); return r.blob(); })
    .then(function(blob){
      if(f.size&&blob.size!==f.size) throw new Error('size mismatch, got '+blob.size+' of '+f.size+' bytes');
      msg.textContent='Pausing the LEDs for the update...';
      return pauseStream(240).then(function(){ return blob; });
    })
    .then(function(blob){
      bar.style.display='block'; bar.value=0;
      msg.textContent='Uploading to the device. Do not switch it off.';
      var fd=new FormData(); fd.append('update',blob,'firmware.bin');
      var x=new XMLHttpRequest();
      // the stock upload address checks that name, board and size fit this device
      x.open('POST','/ota',true);
      x.setRequestHeader('hyperk-ota-firmware-size',blob.size);
      x.setRequestHeader('hyperk-ota-firmware-name',f.name);
      x.upload.onprogress=function(e){ if(e.lengthComputable){ bar.value=Math.round(e.loaded/e.total*100); msg.textContent='Flashing: '+bar.value+'%'; } };
      x.onload=function(){
        if(x.status===200){ $('otaCheckBtn').disabled=false; msg.textContent='Update successful. The device is rebooting, reload this page in about 30 seconds.'; }
        else fail('Flash failed: '+(x.responseText||x.status)+'.');
      };
      x.onerror=function(){ fail('Connection lost during upload.'); };
      x.send(fd);
    })
    .catch(function(e){ fail('Download failed ('+e.message+').'); });
}

findApi().then(function(){
  refresh(true);
  setupOta();
  setInterval(function(){refresh(false);},10000);
});
</script>
</body>
</html>
)HTML";

// Wrapper for the stock pages. Served in place of /index.html, /settings.html and
// /stats.html unless the request carries "raw". Different delimiter than the page
// above on purpose: export_daylight_page.py collects every R"HTML( piece.
static const char DAYLIGHT_SHELL_HTML[] PROGMEM = R"SHELL(<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Hyperk</title>
<style>html{background:#13171f}</style>
</head>
<body>
<script>
(function(){
  var raw=location.pathname+(location.search?location.search+'&':'?')+'raw=1';
  fetch(raw).then(function(r){
    if(!r.ok) throw new Error();
    return r.text();
  }).then(function(t){
    // Menu links with an address of their own. The browser keeps stock pages for
    // a year, so an address it may hold without the entry must not be used.
    t=t.replace(/href="\/(index|settings|stats)\.html[^"]*"/g,'href="/$1.html?m=1"');
    t=t.replace(/(<li><a href="\/stats\.html[^"]*">Stats<\/a><\/li>)/,
      '$1\n      <li><a href="/daylight.html?d=)SHELL" HYPERK_DAYLIGHT_BUILD R"SHELL(">Daylight</a></li>');
    document.open(); document.write(t); document.close();
  }).catch(function(){ location.replace(raw); });
})();
</script>
</body>
</html>
)SHELL";
