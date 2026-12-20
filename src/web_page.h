#pragma once
#include <Arduino.h>

// BTT-style layout (tabs, collapsible cards), flat black and white styling.
static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>PopStatus</title>
<style>
:root{--bg:#000;--primary:#fff;--card:#000;--text:#fff}
*{box-sizing:border-box}
body{margin:0;background:#000;color:#fff;font-family:system-ui,Arial,sans-serif}
.title{border-bottom:1px solid #fff;padding:14px 14px 10px;text-align:center}
.title h1{margin:0;font-size:26px;font-weight:600;color:#fff}
.title div{font-size:12px;color:#aaa;margin-top:2px}
.pbar{height:3px;background:#222}.pbar i{display:block;height:100%;background:#fff;width:0}
#status{text-align:center;color:#aaa;font-size:13px;padding-top:8px}
.page{display:none;width:90%;max-width:620px;margin:0 auto;padding:24px 0 150px;flex-direction:column;gap:20px}
.page.active{display:flex}
.page>h2{margin:0;text-align:center;color:#fff;font-size:20px;font-weight:600}
.panel{background:#000;border:1px solid #fff;padding:14px}
.panel>.hd{display:flex;justify-content:space-between;align-items:center;cursor:pointer}
.panel>.hd span{font-size:1.05rem;font-weight:600;color:#fff}
.panel>.hd b{color:#fff;font-size:18px}
.panel .bd{display:flex;flex-direction:column;gap:1.1rem;margin-top:1.1rem}
.panel.shut .bd{display:none}
.item{display:flex;flex-direction:column;gap:.5rem}
.item>label,.lab{font-size:.9rem;color:#ccc;display:flex;justify-content:space-between}
.pair{display:flex;gap:12px}.pair .item{flex:1}
input[type=text],input[type=number],input[type=password],select{width:100%;height:44px;padding:8px 12px;font-size:1rem;background:#000;border:1px solid #fff;border-radius:0;color:#fff}
select{appearance:none;background-image:linear-gradient(45deg,transparent 50%,#fff 50%),linear-gradient(135deg,#fff 50%,transparent 50%);background-position:calc(100% - 20px) 19px,calc(100% - 14px) 19px;background-size:6px 6px;background-repeat:no-repeat}
input:focus,select:focus{outline:none;border-color:#fff;background-color:#111}
input[type=color]{width:100%;height:44px;padding:3px;background:#000;border:1px solid #fff;border-radius:0}
input[type=range]{width:100%;accent-color:#fff;height:28px}
.btn{width:100%;padding:12px 0;border:1px solid #fff;border-radius:0;background:#000;color:#fff;font-size:1rem;cursor:pointer}
.btn:active{background:#fff;color:#000}
.btn.grey{background:#000}
.sw{position:relative;width:60px;height:32px;display:inline-block}
.sw input{display:none}
.sw i{position:absolute;inset:0;background:#000;border:1px solid #fff;cursor:pointer}
.sw i:before{content:"";position:absolute;width:22px;height:22px;left:4px;top:4px;background:#fff}
.sw input:checked+i{background:#fff}
.sw input:checked+i:before{transform:translateX(28px);background:#000}
.row{display:flex;justify-content:space-between;align-items:center}
.small{color:#999;font-size:12px}
nav{position:fixed;bottom:0;left:0;width:100%;background:#000;border-top:1px solid #fff;display:flex;justify-content:space-around;padding:8px 0 10px}
nav button{border:none;background:none;cursor:pointer;display:flex;flex-direction:column;align-items:center;color:#888;font-size:12px;gap:4px}
nav button div{width:48px;height:48px;display:flex;justify-content:center;align-items:center;border:1px solid #888;font-size:22px}
nav button.active{color:#fff}
nav button.active div{background:#fff;color:#000;border-color:#fff}
.savebar{position:fixed;bottom:86px;left:0;width:100%;display:flex;justify-content:center;gap:10px;pointer-events:none}
.savebar button{pointer-events:auto;width:60%;max-width:300px;background:rgba(0,0,0,.85)}
.savebar #save{background:rgba(192,46,47,.92);border-color:#C02E2F}
</style></head><body>
<div class="title"><h1>PopStatus</h1><div id="ver"></div></div>
<div class="pbar"><i id="pbar"></i></div>
<div id="status">Loading...</div>

<div class="page active" id="p_light"><h2>Lights</h2>
  <div class="panel"><div class="bd" style="margin:0">
    <div class="row"><span>Light on</span><label class="sw"><input type="checkbox" id="onoff"><i></i></label></div>
    <div class="item"><label>Brightness</label><input type="range" id="master" min="1" max="100"></div>
    <div class="item"><label>Direction</label><select id="reverse"><option value="0">Normal</option><option value="1">Reversed</option></select></div>
    <div class="row"><span>Always on</span><label class="sw"><input type="checkbox" id="manual"><i></i></label></div>
  </div></div>
  <div class="panel" id="manualCard"><div class="hd"><span>Always on effect</span><b>&#9662;</b></div><div class="bd">
    <div id="manualBox" style="display:flex;flex-direction:column;gap:1.1rem"></div>
    <button class="btn" id="setAlways">Set as always on</button>
  </div></div>
  <h2 style="font-size:18px;margin-top:6px">Printer status</h2>
  <div class="small" style="text-align:center;margin-top:-14px" id="stNote"></div>
  <div id="stateCards" style="display:flex;flex-direction:column;gap:24px"></div>
</div>

<div class="page" id="p_printer"><h2>Printer</h2>
  <div class="panel"><div class="bd" style="margin:0">
    <button class="btn" id="scan">Find printers</button>
    <div id="found" style="display:flex;flex-direction:column;gap:10px"></div>
  </div></div>
  <div class="panel"><div class="bd" style="margin:0">
    <div class="item"><label>Printer IP</label><input type="text" id="printerHost" placeholder="192.168.x.x"></div>
    <div class="item"><label>Port</label><input type="number" id="printerPort"></div>
    <div class="item"><label>Show complete for (seconds)</label><input type="number" id="hold"></div>
    <div class="item"><label>Sound sensitivity</label><input type="range" id="mic" min="1" max="100"></div>
  </div></div>
</div>

<div class="page" id="p_wifi"><h2>Wi-Fi</h2>
  <div class="panel"><div class="bd" style="margin:0">
    <div class="item"><label>Network</label><input type="text" id="ssid"></div>
    <div class="item"><label>Password</label><input type="password" id="pass" placeholder="leave empty to keep"></div>
    <div class="item"><label>Device name</label><input type="text" id="host"><span class="small">Reach it at name.local</span></div>
  </div></div>
</div>

<div class="page" id="p_sys"><h2>Device</h2>
  <div class="panel"><div class="bd" style="margin:0">
    <div class="item"><label>LED count</label><input type="number" id="leds" min="1" max="60"></div>
    <div class="item"><label>Colour order</label><select id="order"><option value="0">GRB</option><option value="1">RGB</option><option value="2">BRG</option><option value="3">RBG</option><option value="4">GBR</option><option value="5">BGR</option></select></div>
    <div class="item"><label>Power limit (mA)</label><input type="number" id="power" min="100" max="2000"></div>
  </div></div>
  <div class="panel"><div class="bd" style="margin:0">
    <form id="ota" method="POST" action="/ota" enctype="multipart/form-data" class="item"><label>Firmware update</label><input type="file" name="fw" accept=".bin" style="color:#ccc"><button class="btn">Upload firmware</button></form>
    <a href="/quick" style="color:#aaa;text-align:center;font-size:14px">Phone shortcut page (save this to your home screen)</a>
    <button class="btn grey" id="reboot">Restart</button>
  </div></div>
</div>

<div class="savebar"><button class="btn" id="save">Save</button></div>
<nav>
  <button class="active" data-p="p_light"><div>&#9728;</div>Lights</button>
  <button data-p="p_printer"><div>&#9881;</div>Printer</button>
  <button data-p="p_wifi"><div>&#9990;</div>Wi-Fi</button>
  <button data-p="p_sys"><div>&#9776;</div>Device</button>
</nav>

<script>
const $=id=>document.getElementById(id);
let C=null,EFFECTS=[],STATES=[],activeBox=null;
const stripH=c=>c.replace('#','').toUpperCase();
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{
  document.querySelectorAll('nav button').forEach(x=>x.classList.toggle('active',x===b));
  document.querySelectorAll('.page').forEach(p=>p.classList.toggle('active',p.id===b.dataset.p));
  window.scrollTo(0,0);
});
// colour 1, colour 2 per effect (same order as the effect list); picking an effect loads these, then you can change them
const PRE=[['000000','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['0080FF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],
['FFFFFF','0040FF'],['FFFFFF','000000'],['FF0000','000000'],['FF0000','000000'],['FFC020','FFFFFF'],['0040FF','000000'],['2080FF','000000'],['40A0FF','000000'],
['FF0000','000000'],['00D0FF','FF8000'],['00FF40','000000'],['FF0000','FFFFFF'],['40C0FF','000000'],['FFFFFF','2060FF'],['FF8000','0080FF'],['60A0FF','FFFFFF'],['FF3010','60A0FF'],
['FF0000','FFFFFF'],['FF0000','0000FF'],['FF0000','FFFFFF'],['FF8000','000000'],['FF8000','000000'],['FF8000','000000'],['FFF0C0','001028'],['FF9020','FFD080'],['FF4000','FFC000'],['FF4020','300040'],['00FF80','A040FF'],['0060FF','FFFFFF'],['2030A0','C0D0FF'],['60A0FF','001030'],['FFFFFF','001030'],['FF2000','FFD060'],['FF0020','000000'],['FF0000','00FF00'],['FF6000','8000FF'],['FF4040','40A0FF'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','6080FF'],['60C0FF','FF4000'],['FF3000','0040FF'],['FFE000','FF2020'],['FF40C0','100010'],['00FF60','001008'],['FF00A0','0040FF'],['80C0FF','000000']];
function lookBox(look){
  const d=document.createElement('div');d.style.cssText='display:flex;flex-direction:column;gap:1.1rem';
  d.innerHTML=`
  <div class="item"><label>Effect</label><select class="e"></select></div>
  <div class="pair"><div class="item"><label>Colour 1</label><input type="color" class="c1"></div><div class="item"><label>Colour 2</label><input type="color" class="c2"></div></div>
  <div class="item"><label>Speed</label><input type="range" class="sp" min="1" max="100"></div>
  <div class="item"><label>Brightness</label><input type="range" class="br" min="1" max="100"></div>
  <div class="row"><span>React to sound</span><label class="sw"><input type="checkbox" class="rc"><i></i></label></div>
  <button class="btn grey try">Preview on the light</button>`;
  const e=d.querySelector('.e');EFFECTS.forEach((n,i)=>e.add(new Option(n,i)));
  e.value=look.effect;d.querySelector('.c1').value='#'+look.c1;d.querySelector('.c2').value='#'+look.c2;
  d.querySelector('.sp').value=look.speed;d.querySelector('.br').value=look.bright;d.querySelector('.rc').checked=!!look.react;
  e.onchange=()=>{const p=PRE[+e.value];if(!p)return;d.querySelector('.c1').value='#'+p[0];d.querySelector('.c2').value='#'+p[1];d.querySelector('.sp').value=50;d.querySelector('.br').value=80;};
  d.addEventListener('input',()=>activeBox=d);d.addEventListener('change',()=>activeBox=d);
  d.get=()=>({effect:+e.value,c1:stripH(d.querySelector('.c1').value),c2:stripH(d.querySelector('.c2').value),speed:+d.querySelector('.sp').value,bright:+d.querySelector('.br').value,react:d.querySelector('.rc').checked});
  d.querySelector('.try').onclick=()=>fetch('/api/preview',{method:'POST',body:JSON.stringify(d.get())});
  return d;
}
let stateBoxes=[],manualBox=null;
function build(){
  $('onoff').checked=C.on;$('master').value=C.master;$('reverse').value=C.reverse?1:0;$('manual').checked=C.manual;
  $('printerHost').value=C.printerHost;$('printerPort').value=C.printerPort;$('hold').value=C.hold;$('mic').value=C.mic;
  $('ssid').value=C.ssid;$('host').value=C.host;$('leds').value=C.leds;$('order').value=C.order;$('power').value=C.power;
  $('manualBox').innerHTML='';manualBox=lookBox(C.manualLook);$('manualBox').appendChild(manualBox);
  $('stateCards').innerHTML='';stateBoxes=[];
  C.states.forEach((l,i)=>{
    const p=document.createElement('div');p.className='panel shut';
    p.innerHTML=`<div class="hd"><span>${STATES[i]}</span><b>&#9662;</b></div><div class="bd"></div>`;
    const b=lookBox(l);p.querySelector('.bd').appendChild(b);stateBoxes.push(b);
    p.querySelector('.hd').onclick=()=>p.classList.toggle('shut');
    $('stateCards').appendChild(p);
  });
  const mc=$('manualCard');showMode();
  mc.querySelector('.hd').onclick=()=>mc.classList.toggle('shut');
}
function showMode(){C.manual=$('manual').checked;$('manualCard').style.display=C.manual?'block':'none';$('stNote').textContent=C.manual?'Not used while Always on is switched on':'';}
const post=o=>fetch('/api/config',{method:'POST',body:JSON.stringify(o)});
$('manual').onchange=()=>{showMode();post({manual:C.manual})};
$('setAlways').onclick=async()=>{
  $('manual').checked=true;showMode();
  const r=await post({manual:true,manualLook:manualBox.get()});
  const b=$('setAlways');b.textContent=r.ok?'Set':'Failed';setTimeout(()=>b.textContent='Set as always on',1800);
};
$('onoff').onchange=()=>fetch('/api/config',{method:'POST',body:JSON.stringify({on:$('onoff').checked})});
$('master').oninput=()=>fetch('/api/config',{method:'POST',body:JSON.stringify({master:+$('master').value,live:1})});
$('save').onclick=async()=>{
  const body={master:+$('master').value,reverse:$('reverse').value=='1',manual:$('manual').checked,
    printerHost:$('printerHost').value.trim(),printerPort:+$('printerPort').value,hold:+$('hold').value,mic:+$('mic').value,
    ssid:$('ssid').value,host:$('host').value.trim(),leds:+$('leds').value,order:+$('order').value,power:+$('power').value,
    manualLook:manualBox.get(),states:stateBoxes.map(b=>b.get()),save:1};
  if($('pass').value)body.pass=$('pass').value;
  const r=await fetch('/api/config',{method:'POST',body:JSON.stringify(body)});
  if(r.ok&&activeBox)fetch('/api/preview',{method:'POST',body:JSON.stringify(activeBox.get())});
  const b=$('save');b.textContent=r.ok?'Saved':'Failed';setTimeout(()=>b.textContent='Save',1800);
};
$('scan').onclick=async()=>{
  const b=$('scan'),f=$('found');b.textContent='Loading...';f.innerHTML='';
  await fetch('/api/scan',{method:'POST'});
  const t=setInterval(async()=>{
    const s=await (await fetch('/api/scan')).json();
    f.innerHTML='';
    s.list.forEach(p=>{const x=document.createElement('button');x.className='btn grey';x.textContent=p.name+'  '+p.ip;
      x.onclick=async()=>{$('printerHost').value=p.ip;$('printerPort').value=7125;
        await fetch('/api/config',{method:'POST',body:JSON.stringify({printerHost:p.ip,printerPort:7125})});x.textContent='Set';};
      f.appendChild(x);});
    if(s.state==2){clearInterval(t);b.textContent='Find printers';if(!s.list.length)f.innerHTML='<div class="small" style="text-align:center">None found</div>';}
  },1000);
};
$('reboot').onclick=()=>fetch('/api/reboot',{method:'POST'});
async function poll(){
  try{const s=await (await fetch('/api/status')).json();
    $('status').style.display='none';
    $('pbar').style.width=(s.progress*100)+'%';$('ver').textContent='Firmware '+s.fw;}
  catch(e){$('status').style.display='block';$('status').textContent='Loading...'}
  setTimeout(poll,1500);
}
(async()=>{
  const m=await (await fetch('/api/meta')).json();EFFECTS=m.effects;STATES=m.states;
  C=await (await fetch('/api/config')).json();build();poll();
})();
</script></body></html>)HTML";
