#pragma once
#include <Arduino.h>

// One-tap page meant to be saved to a phone's home screen.
static const char QUICK_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<link rel="manifest" href="/manifest.json"><link rel="icon" href="/icon.svg"><link rel="apple-touch-icon" href="/icon.svg">
<meta name="theme-color" content="#000000"><meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="PopStatus"><meta name="apple-mobile-web-app-status-bar-style" content="black">
<title>PopStatus</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:#000;color:#fff;font-family:system-ui,Arial,sans-serif;padding:14px 14px 40px}
.top{display:flex;gap:10px;margin-bottom:14px}
.top button{flex:1}
button{height:54px;background:#000;color:#fff;border:1px solid #fff;border-radius:0;font-size:15px;padding:0 6px}
button:active{background:#fff;color:#000}
button.on{background:#fff;color:#000}
.grid{display:grid;grid-template-columns:repeat(2,1fr);gap:10px}
.grid button{display:flex;align-items:center;justify-content:center;gap:10px;text-align:left}
.dot{width:14px;height:14px;border-radius:50%;flex:none}
input[type=range]{width:100%;accent-color:#fff;height:34px;margin:6px 0 16px}
a{color:#888;font-size:13px;display:block;text-align:center;margin-top:22px}
</style></head><body>
<input type="range" id="br" min="1" max="100">
<div class="top"><button id="pw">Light</button><button id="fp">Follow printer</button><button id="r3">Random 3</button></div>
<div class="grid" id="g"></div>
<a href="/">All settings</a>
<script>
const $=id=>document.getElementById(id);
const PRE=[['000000','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['0080FF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','000000'],
['FFFFFF','0040FF'],['FFFFFF','000000'],['FF0000','000000'],['FF0000','000000'],['FFC020','FFFFFF'],['0040FF','000000'],['2080FF','000000'],['40A0FF','000000'],
['FF0000','000000'],['00D0FF','FF8000'],['00FF40','000000'],['FF0000','FFFFFF'],['40C0FF','000000'],['FFFFFF','2060FF'],['FF8000','0080FF'],['60A0FF','FFFFFF'],['FF3010','60A0FF'],
['FF0000','FFFFFF'],['FF0000','0000FF'],['FF0000','FFFFFF'],['FF8000','000000'],['FF8000','000000'],['FF8000','000000'],['FFF0C0','001028'],['FF9020','FFD080'],['FF4000','FFC000'],['FF4020','300040'],['00FF80','A040FF'],['0060FF','FFFFFF'],['2030A0','C0D0FF'],['60A0FF','001030'],['FFFFFF','001030'],['FF2000','FFD060'],['FF0020','000000'],['FF0000','00FF00'],['FF6000','8000FF'],['FF4040','40A0FF'],['FFFFFF','000000'],['FFFFFF','000000'],['FFFFFF','6080FF'],['60C0FF','FF4000'],['FF3000','0040FF'],['FFE000','FF2020'],['FF40C0','100010'],['00FF60','001008'],['FF00A0','0040FF'],['80C0FF','000000'],['FF3000','00A0FF'],
['FF0000','000000'],['40FF20','FF2000'],['FF1800','FFFFFF'],['FFFFFF','000000'],['2050FF','FFFFFF'],['FF0000','FFFFFF'],['FFFFFF','000000'],['40A0FF','FF2000'],['40FF40','40C0FF'],['FF2000','FFD040']];
const post=o=>fetch('/api/config',{method:'POST',body:JSON.stringify(o)});
let C,E=[];
function paint(){
  $('pw').className=C.on?'on':'';$('pw').textContent=C.on?'Light on':'Light off';
  $('fp').className=C.manual?'':'on';
  document.querySelectorAll('#g button').forEach((b,k)=>b.className=(C.manual&&C.manualLook.effect==k+1)?'on':'');
}
(async()=>{
  E=(await (await fetch('/api/meta')).json()).effects;
  C=await (await fetch('/api/config')).json();
  $('br').value=C.master;
  E.forEach((n,i)=>{if(i==0)return;const b=document.createElement('button');
    b.innerHTML='<i class="dot" style="background:#'+PRE[i][0]+'"></i><span>'+n+'</span>';
    b.onclick=()=>{const l={effect:i,c1:PRE[i][0],c2:PRE[i][1],speed:50,bright:100};
      C.manual=true;C.manualLook=Object.assign({},C.manualLook,l);C.on=true;
      post({manual:true,on:true,triple:false,manualLook:l});paint();};
    $('g').appendChild(b);});
  paint();
})();
$('pw').onclick=()=>{C.on=!C.on;post({on:C.on});paint();};
$('fp').onclick=()=>{C.manual=false;post({manual:false});paint();};
$('r3').onclick=()=>{
  const ok=[];E.forEach((n,i)=>{if(i>1&&i!=8&&i!=9&&PRE[i])ok.push(i);});
  const pick=[];while(pick.length<3){const i=ok[Math.floor(Math.random()*ok.length)];if(!pick.includes(i))pick.push(i);}
  const ls=pick.map(i=>({effect:i,c1:PRE[i][0],c2:PRE[i][1],speed:50,bright:100}));
  C.manual=true;C.on=true;post({manual:true,on:true,triple:true,tripleLooks:ls});paint();};
$('br').oninput=()=>fetch('/api/config',{method:'POST',body:JSON.stringify({master:+$('br').value,live:1})});
$('br').onchange=()=>post({master:+$('br').value});
</script></body></html>)HTML";

static const char MANIFEST_JSON[] PROGMEM =
  "{\"name\":\"PopStatus\",\"short_name\":\"PopStatus\",\"start_url\":\"/quick\",\"display\":\"standalone\","
  "\"background_color\":\"#000000\",\"theme_color\":\"#000000\","
  "\"icons\":[{\"src\":\"/icon.svg\",\"sizes\":\"any\",\"type\":\"image/svg+xml\",\"purpose\":\"any\"}]}";

static const char ICON_SVG[] PROGMEM =
  "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><rect width='100' height='100' fill='#000'/>"
  "<rect x='10' y='44' width='80' height='12' fill='none' stroke='#fff' stroke-width='3'/>"
  "<rect x='14' y='48' width='24' height='4' fill='#f00'/></svg>";
