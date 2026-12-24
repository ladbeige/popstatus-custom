#pragma once
#include <Arduino.h>

// Settings page: live view of the bar on top, effects as tiles, flat black and white.
static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>PopStatus</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:#000;color:#fff;font-family:system-ui,Arial,sans-serif;padding-bottom:84px}
#top{position:sticky;top:0;z-index:5;background:#000;width:92%;max-width:640px;margin:0 auto;border:1px solid #fff;border-top:0;padding:8px 10px 6px}
.hdr{display:flex;align-items:center;justify-content:space-between;margin-bottom:6px}
.hdr b{font-size:15px;font-weight:600}
.hdr span{color:#999;font-size:12px;flex:1;text-align:right;padding-right:12px}
#bar{display:flex;gap:2px;height:22px;margin-bottom:4px}
#bar i{flex:1;background:#111;border:1px solid #333}
.page{display:none;width:92%;max-width:640px;margin:0 auto;padding:18px 0;flex-direction:column;gap:16px}
.page.active{display:flex}
.seg{display:flex;border:1px solid #fff}
.seg button{flex:1;height:46px;background:#000;color:#fff;border:0;border-right:1px solid #fff;font-size:14px;cursor:pointer}
.seg button:last-child{border-right:0}
.seg button.on{background:#fff;color:#000}
.btn{display:block;width:100%;padding:13px 0;border:1px solid #fff;background:#000;color:#fff;font-size:1rem;text-align:center;text-decoration:none;cursor:pointer;border-radius:0}
.btn:active{background:#fff;color:#000}
h3{margin:18px 0 8px;font-size:13px;font-weight:600;color:#aaa}
.grid{display:grid;grid-template-columns:repeat(2,1fr);gap:8px}
.tile{display:flex;align-items:center;gap:6px;min-height:46px;padding:6px 8px;background:#000;color:#fff;border:1px solid #fff;font-size:13px;text-align:left;cursor:pointer;border-radius:0}
.tile i{width:12px;height:12px;flex:none;border:1px solid #555}
.tile.sel{background:#fff;color:#000}
.tune{margin-top:20px;display:flex;flex-direction:column;gap:16px;border-top:1px solid #fff;padding-top:16px}
.item{display:flex;flex-direction:column;gap:8px}
.item>label{font-size:14px;color:#ccc}
.pair{display:flex;gap:12px}.pair .item{flex:1}
input[type=color]{width:100%;height:44px;padding:3px;background:#000;border:1px solid #fff;border-radius:0}
input[type=range]{width:100%;accent-color:#fff;height:22px;margin:0}
input[type=text],input[type=number],input[type=password],select{width:100%;height:44px;padding:8px 12px;font-size:1rem;background:#000;border:1px solid #fff;border-radius:0;color:#fff}
.row{display:flex;justify-content:space-between;align-items:center;font-size:15px}
.sw{position:relative;width:46px;height:24px;display:inline-block;flex:none}
.sw input{display:none}
.sw i{position:absolute;inset:0;background:#000;border:1px solid #fff;cursor:pointer}
.sw i:before{content:"";position:absolute;width:16px;height:16px;left:3px;top:3px;background:#fff}
.sw input:checked+i{background:#fff}
.sw input:checked+i:before{transform:translateX(22px);background:#000}
.line{display:flex;align-items:center;gap:10px;width:100%;min-height:52px;padding:8px 12px;background:#000;color:#fff;border:1px solid #fff;font-size:15px;text-align:left;cursor:pointer;border-radius:0;margin-bottom:8px}
.line i{width:16px;height:16px;flex:none;border:1px solid #555}
.line span{flex:1}.line em{font-style:normal;color:#999;font-size:13px}
.zone .body{display:none;border:1px solid #fff;border-top:0;padding:12px;margin:-8px 0 8px}
.zone.open .body{display:block}
.sheet{position:fixed;inset:0;background:#000;z-index:20;overflow:auto;padding:16px 4%}
.sheet[hidden]{display:none}
.sheetbox{max-width:640px;margin:0 auto}
.sheetbox .row{margin-bottom:6px}.sheetbox .row .btn{width:auto;padding:10px 22px}
.sec{border:1px solid #fff;padding:14px;display:flex;flex-direction:column;gap:14px}
.sec>b{font-size:15px}
nav{position:fixed;bottom:0;left:0;width:100%;background:#000;border-top:1px solid #fff;display:flex}
nav button{flex:1;height:60px;background:#000;color:#888;border:0;font-size:15px;cursor:pointer}
nav button.on{background:#fff;color:#000}
#toast{position:fixed;left:50%;bottom:74px;transform:translateX(-50%);background:#fff;color:#000;padding:8px 18px;font-size:14px;display:none;z-index:30}
.small{color:#999;font-size:12px}
[hidden]{display:none!important}
</style></head><body>
<div id="top">
  <div class="hdr"><b>PopStatus</b><span id="info"></span><label class="sw"><input type="checkbox" id="onoff"><i></i></label></div>
  <div id="bar"></div>
  <input type="range" id="master" min="1" max="100">
</div>

<div class="page active" id="p_light">
  <button class="btn" id="demo">Demo</button>
  <div class="seg" id="mode"><button data-m="follow">Follow printer</button><button data-m="one">One effect</button><button data-m="three">Three in one</button></div>
  <div id="m_follow"><div id="stateRows"></div></div>
  <div id="m_one"></div>
  <div id="m_three"><button class="btn" id="rand3" style="margin-bottom:12px">Random 3</button><div id="zones"></div></div>
  <a class="btn" href="/music">React to a song</a>
</div>

<div class="page" id="p_setup">
  <div class="sec"><b>Printer</b>
    <button class="btn" id="scan">Find printers</button>
    <div id="found" style="display:flex;flex-direction:column;gap:10px"></div>
    <div class="item"><label>Printer IP</label><input type="text" id="printerHost" placeholder="192.168.x.x"></div>
    <div class="item"><label>Port</label><input type="number" id="printerPort"></div>
    <div class="item"><label>Show complete for (seconds)</label><input type="number" id="hold"></div>
    <div class="item"><label>Turn off after a print finishes (minutes, 0 = never)</label><input type="number" id="offmin" min="0" max="1440"></div>
  </div>
  <div class="sec"><b>Sound</b>
    <div class="item"><label>Microphone sensitivity</label><input type="range" id="mic" min="1" max="100"></div>
  </div>
  <div class="sec"><b>Wi-Fi</b>
    <div class="item"><label>Network</label><input type="text" id="ssid"></div>
    <div class="item"><label>Password</label><input type="password" id="pass" placeholder="leave empty to keep"></div>
    <div class="item"><label>Device name</label><input type="text" id="host"></div>
  </div>
  <div class="sec"><b>Lights</b>
    <div class="item"><label>Direction</label><select id="reverse"><option value="0">Normal</option><option value="1">Reversed</option></select></div>
    <div class="item"><label>LED count</label><input type="number" id="leds" min="1" max="60"></div>
    <div class="item"><label>Only light the first (0 = all)</label><input type="number" id="lit" min="0" max="60"></div>
    <div class="item"><label>Colour order</label><select id="order"><option value="0">GRB</option><option value="1">RGB</option><option value="2">BRG</option><option value="3">RBG</option><option value="4">GBR</option><option value="5">BGR</option></select></div>
    <div class="item"><label>Power limit (mA)</label><input type="number" id="power" min="100" max="2000"></div>
  </div>
  <button class="btn" id="save">Save</button>
  <div class="sec"><b>Device</b>
    <form id="ota" method="POST" action="/ota" enctype="multipart/form-data" class="item"><label>Firmware update</label><input type="file" name="fw" accept=".bin" style="color:#ccc"><button class="btn">Upload firmware</button></form>
    <a class="btn" href="/quick">Phone page</a>
    <button class="btn" id="reboot">Restart</button>
    <button class="btn" id="defaults">Back to defaults</button>
    <div class="item" id="sure" hidden><label>Are you sure? All your light settings go back to how they came. Wi-Fi and printer stay.</label>
      <div class="pair"><button class="btn" id="sureNo">Cancel</button><button class="btn" id="sureYes">Yes, reset</button></div></div>
  </div>
</div>

<div class="sheet" id="sheet" hidden><div class="sheetbox"><div class="row"><b id="sheetT"></b><button class="btn" id="sheetX">Done</button></div><div id="sheetB"></div></div></div>
<div id="toast"></div>
<nav><button class="on" data-p="p_light">Lights</button><button data-p="p_setup">Setup</button></nav>

<script>
const $=id=>document.getElementById(id);
const stripH=c=>c.replace('#','').toUpperCase();
const PRE=[['000000','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['0080FF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],
['FFFFFF','0040FF'],['FFFFFF','000000'],['FF0000','000000'],['FF0000','000000'],['FFC020','FFFFFF'],['0040FF','000000'],['2080FF','000000'],['40A0FF','000000'],
['FF0000','000000'],['00D0FF','FF8000'],['00FF40','000000'],['FF0000','FFFFFF'],['40C0FF','000000'],['FFFFFF','2060FF'],['FF8000','0080FF'],['60A0FF','FFFFFF'],['FF3010','60A0FF'],
['FF0000','FFFFFF'],['FF0000','0000FF'],['FF0000','FFFFFF'],['FF8000','000000'],['FF8000','000000'],['FF8000','000000'],['FFF0C0','001028'],['FF9020','FFD080'],['FF4000','FFC000'],['FF4020','300040'],['00FF80','A040FF'],['0060FF','FFFFFF'],['2030A0','C0D0FF'],['60A0FF','001030'],['FFFFFF','001030'],['FF2000','FFD060'],['FF0020','000000'],['FF0000','00FF00'],['FF6000','8000FF'],['FF4040','40A0FF'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','6080FF'],['60C0FF','FF4000'],['FF3000','0040FF'],['FFE000','FF2020'],['FF40C0','100010'],['00FF60','001008'],['FF00A0','0040FF'],['80C0FF','000000'],['FF3000','00A0FF'],
['FF0000','000000'],['40FF20','FF2000'],['FF1800','FFFFFF'],['FFFFFF','000000'],['2050FF','FFFFFF'],['FF0000','FFFFFF'],['FFFFFF','000000'],['40A0FF','FF2000'],['40FF40','40C0FF'],['FF2000','FFD040']];
const GR=[['Basic',['Solid','Breathing','Flashing','Flowing','Marquee','Colour cycle','Rainbow','Progress bar','Sound reactive','Off']],
['Sci-fi',['Knight Rider','Cylon eye','Flux capacitor','Lightsaber','Warp core','Tractor beam','HAL 9000','Tron light cycles','Matrix rain','Red alert','Arc reactor','Hyperspace jump','Portal','Teleporter','Proton pack','KITT voice','Ghost detector','Self-destruct','Five tones','Police box']],
['Vehicles',['Ambulance','Police','Fire engine','Hazard lights','Turn signal','Tow truck beacon']],
['Cosy',['Candle','Campfire','Lava lamp','Lighthouse','Neon sign','Heartbeat']],
['Nature',['Aurora','Ocean waves','Thunderstorm','Rain','Snowfall','Sunrise']],
['Party',['Christmas lights','Halloween','Fireworks','Disco','Strobe','Twinkling stars']],
['Fun',['Comet','Meteor shower','Bouncing ball','Pac-Man','Sonar','Plasma']],
['Games',['Race start','Star power','Shield recharge','Space Invaders','Boss fight']],
['Music',['Live band']]];
let C,EF=[],ST=[],mode='follow';
const post=o=>fetch('/api/config',{method:'POST',body:JSON.stringify(o)});
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(toast.t);toast.t=setTimeout(()=>e.style.display='none',1200);}
let liveT,saveT,pend={};
function push(o){
  Object.assign(pend,o);
  clearTimeout(liveT);liveT=setTimeout(()=>post(Object.assign({live:1},pend)),80);
  clearTimeout(saveT);saveT=setTimeout(async()=>{const p=pend;pend={};const r=await post(p);toast(r.ok?'Saved':'Failed');},1500);
}

function editor(look,opt,cb){
  const el=document.createElement('div');
  let cur=Object.assign({},look),h='';
  GR.forEach(g=>{
    h+='<h3>'+g[0]+'</h3><div class="grid">'+g[1].map(n=>{const i=EF.indexOf(n);return i<0?'':'<button class="tile" data-i="'+i+'"><i style="background:#'+PRE[i][0]+'"></i><i style="background:#'+PRE[i][1]+'"></i>'+n+'</button>';}).join('')+'</div>';
  });
  h+='<div class="tune"><div class="pair"><div class="item"><label>Colour 1</label><input type="color" class="c1"></div><div class="item"><label>Colour 2</label><input type="color" class="c2"></div></div>'+
    '<div class="item"><label>Speed</label><input type="range" class="sp" min="1" max="100"></div>'+
    '<div class="item"><label>Brightness</label><input type="range" class="br" min="1" max="100"></div>'+
    '<div class="row"><span>React to sound</span><label class="sw"><input type="checkbox" class="rc"><i></i></label></div>'+
    (opt.band?'<div class="item"><label>Follows the music</label><select class="bd"><option value="0">Nothing</option><option value="1">Bass (drums)</option><option value="2">Mids (instruments)</option><option value="3">Highs (cymbals)</option></select></div>':'')+'</div>';
  el.innerHTML=h;
  const q=s=>el.querySelector(s);
  function paint(){
    el.querySelectorAll('.tile').forEach(t=>t.classList.toggle('sel',+t.dataset.i===cur.effect));
    q('.c1').value='#'+cur.c1;q('.c2').value='#'+cur.c2;q('.sp').value=cur.speed;q('.br').value=cur.bright;q('.rc').checked=!!cur.react;
    if(q('.bd'))q('.bd').value=cur.band||0;
  }
  const fire=()=>cb(Object.assign({},cur));
  el.querySelectorAll('.tile').forEach(t=>t.onclick=()=>{const i=+t.dataset.i;cur.effect=i;cur.c1=PRE[i][0];cur.c2=PRE[i][1];cur.speed=50;cur.bright=100;paint();fire();});
  q('.c1').oninput=()=>{cur.c1=stripH(q('.c1').value);fire();};
  q('.c2').oninput=()=>{cur.c2=stripH(q('.c2').value);fire();};
  q('.sp').oninput=()=>{cur.speed=+q('.sp').value;fire();};
  q('.br').oninput=()=>{cur.bright=+q('.br').value;fire();};
  q('.rc').onchange=()=>{cur.react=q('.rc').checked;fire();};
  if(q('.bd'))q('.bd').onchange=()=>{cur.band=+q('.bd').value;fire();};
  paint();
  return el;
}

function openSheet(title,el){$('sheetT').textContent=title;$('sheetB').innerHTML='';$('sheetB').appendChild(el);$('sheet').hidden=false;$('sheet').scrollTop=0;}
$('sheetX').onclick=()=>{$('sheet').hidden=true;};

function buildStates(){
  $('stateRows').innerHTML='';
  C.states.forEach((l,k)=>{
    const b=document.createElement('button');b.className='line';
    b.innerHTML='<i style="background:#'+l.c1+'"></i><span>'+ST[k]+'</span><em>'+EF[l.effect]+'</em>';
    b.onclick=()=>openSheet(ST[k],editor(C.states[k],{},nl=>{
      C.states[k]=nl;b.innerHTML='<i style="background:#'+nl.c1+'"></i><span>'+ST[k]+'</span><em>'+EF[nl.effect]+'</em>';
      fetch('/api/preview',{method:'POST',body:JSON.stringify(nl)});
      push({states:C.states});
    }));
    $('stateRows').appendChild(b);
  });
}
function buildOne(){
  $('m_one').innerHTML='';
  $('m_one').appendChild(editor(C.manualLook,{},l=>{C.manualLook=l;push({manual:true,triple:false,manualLook:l});}));
}
function buildZones(){
  $('zones').innerHTML='';
  ['Left third','Middle third','Right third'].forEach((nm,k)=>{
    const z=document.createElement('div');z.className='zone';
    const head=document.createElement('button');head.className='line';
    const set=l=>{head.innerHTML='<i style="background:#'+l.c1+'"></i><span>'+nm+'</span><em>'+EF[l.effect]+'</em>';};
    set(C.tripleLooks[k]);
    const body=document.createElement('div');body.className='body';
    body.appendChild(editor(C.tripleLooks[k],{band:true},l=>{C.tripleLooks[k]=l;set(l);push({manual:true,triple:true,tripleLooks:C.tripleLooks});}));
    head.onclick=()=>z.classList.toggle('open');
    z.appendChild(head);z.appendChild(body);$('zones').appendChild(z);
  });
}
$('rand3').onclick=()=>{
  const skip=['Off','Solid','Progress bar','Sound reactive','Live band'];
  const ok=[];EF.forEach((n,i)=>{if(!skip.includes(n)&&PRE[i])ok.push(i);});
  const pick=[];while(pick.length<3){const i=ok[Math.floor(Math.random()*ok.length)];if(!pick.includes(i))pick.push(i);}
  C.tripleLooks=pick.map((i,k)=>({effect:i,c1:PRE[i][0],c2:PRE[i][1],speed:50,bright:100,react:false,band:(C.tripleLooks[k]||{}).band||0}));
  buildZones();post({manual:true,triple:true,tripleLooks:C.tripleLooks});
};

function setMode(m,send){
  mode=m;
  document.querySelectorAll('#mode button').forEach(b=>b.classList.toggle('on',b.dataset.m===m));
  $('m_follow').style.display=m==='follow'?'block':'none';
  $('m_one').style.display=m==='one'?'block':'none';
  $('m_three').style.display=m==='three'?'block':'none';
  if(send){
    if(m==='follow')post({manual:false});
    else if(m==='one')post({manual:true,triple:false});
    else post({manual:true,triple:true});
  }
}
document.querySelectorAll('#mode button').forEach(b=>b.onclick=()=>setMode(b.dataset.m,true));
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{
  document.querySelectorAll('nav button').forEach(x=>x.classList.toggle('on',x===b));
  document.querySelectorAll('.page').forEach(p=>p.classList.toggle('active',p.id===b.dataset.p));
  window.scrollTo(0,0);
});
$('onoff').onchange=()=>post({on:$('onoff').checked});
$('master').oninput=()=>post({master:+$('master').value,live:1});
$('master').onchange=()=>post({master:+$('master').value});

$('save').onclick=async()=>{
  const body={reverse:$('reverse').value=='1',printerHost:$('printerHost').value.trim(),printerPort:+$('printerPort').value,hold:+$('hold').value,offMin:+$('offmin').value,mic:+$('mic').value,
    ssid:$('ssid').value,host:$('host').value.trim(),leds:+$('leds').value,lit:+$('lit').value,order:+$('order').value,power:+$('power').value,save:1};
  if($('pass').value)body.pass=$('pass').value;
  const r=await post(body);const b=$('save');b.textContent=r.ok?'Saved':'Failed';setTimeout(()=>b.textContent='Save',1800);
};
$('scan').onclick=async()=>{
  const b=$('scan'),f=$('found');b.textContent='Loading...';f.innerHTML='';
  await fetch('/api/scan',{method:'POST'});
  const t=setInterval(async()=>{
    const s=await (await fetch('/api/scan')).json();
    f.innerHTML='';
    s.list.forEach(p=>{const x=document.createElement('button');x.className='btn';x.textContent=p.name+'  '+p.ip;
      x.onclick=async()=>{$('printerHost').value=p.ip;$('printerPort').value=7125;
        await post({printerHost:p.ip,printerPort:7125});x.textContent='Set';};
      f.appendChild(x);});
    if(s.state==2){clearInterval(t);b.textContent='Find printers';if(!s.list.length)f.innerHTML='<div class="small" style="text-align:center">None found</div>';}
  },1000);
};
$('reboot').onclick=()=>fetch('/api/reboot',{method:'POST'});
const sure=on=>{$('sure').hidden=!on;$('defaults').hidden=on;if(on)$('sure').scrollIntoView({block:'nearest'});};
$('defaults').onclick=()=>sure(true);
$('sureNo').onclick=()=>sure(false);
$('sureYes').onclick=async()=>{
  clearTimeout(liveT);clearTimeout(saveT);pend={};   // an unsaved change must not land on top of the defaults
  let ok=false;try{ok=(await fetch('/api/defaults',{method:'POST'})).ok;}catch(e){}
  toast(ok?'Back to defaults':'Failed');if(ok)setTimeout(()=>location.reload(),900);else sure(false);
};

let demoNow=false;
$('demo').onclick=()=>{demoNow=!demoNow;fetch('/api/demo',{method:'POST',body:JSON.stringify({on:demoNow,ms:2000})});showDemo();};
function showDemo(){const b=$('demo');b.style.background=demoNow?'#fff':'#000';b.style.color=demoNow?'#000':'#fff';}
let busy=false,cells=[];
async function frame(){
  if(busy||document.hidden)return;busy=true;
  try{
    const s=await (await fetch('/api/frame')).text(),n=Math.floor(s.length/6);
    if(cells.length!==n){$('bar').innerHTML='';cells=[];for(let i=0;i<n;i++){const d=document.createElement('i');$('bar').appendChild(d);cells.push(d);}}
    for(let i=0;i<n;i++)cells[i].style.background='#'+s.substr(i*6,6);
  }catch(e){}
  busy=false;
}
setInterval(frame,100);
async function info(){
  try{const s=await (await fetch('/api/status')).json();
    demoNow=!!s.demo;showDemo();$('info').textContent=(s.demo?'Demo: '+s.demo:s.state)+(s.link&&s.state==='Printing'?' '+Math.round(s.progress*100)+'%':'')+'  ·  v'+s.fw;}
  catch(e){$('info').textContent='Connecting...';}
  setTimeout(info,2000);
}
(async()=>{
  const m=await (await fetch('/api/meta')).json();EF=m.effects;ST=m.states;
  C=await (await fetch('/api/config')).json();
  $('onoff').checked=C.on;$('master').value=C.master;$('reverse').value=C.reverse?1:0;
  $('printerHost').value=C.printerHost;$('printerPort').value=C.printerPort;$('hold').value=C.hold;$('offmin').value=C.offMin||0;$('mic').value=C.mic;
  $('ssid').value=C.ssid;$('host').value=C.host;$('leds').value=C.leds;$('lit').value=C.lit||0;$('order').value=C.order;$('power').value=C.power;
  buildStates();buildOne();buildZones();
  setMode(C.manual?(C.triple?'three':'one'):'follow',false);
  info();frame();
})();
</script></body></html>
)HTML";
