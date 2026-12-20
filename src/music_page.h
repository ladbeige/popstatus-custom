#pragma once
#include <Arduino.h>

// Page that reads a song file in the browser and sends three loudness numbers (bass, mids, highs) to the bar.
// The song is played and analysed by the browser only. It is never sent to the device and never leaves the network.
static const char MUSIC_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="/icon.svg"><meta name="theme-color" content="#000000">
<title>PopStatus music</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:#000;color:#fff;font-family:system-ui,Arial,sans-serif;padding:18px;max-width:560px;margin:0 auto}
h1{font-size:18px;font-weight:600;margin:4px 0 6px}
p{color:#999;font-size:13px;line-height:1.5;margin:0 0 16px}
label.f{display:block;border:1px solid #fff;padding:16px;text-align:center;cursor:pointer;margin-bottom:12px}
label.f:hover{background:#fff;color:#000}
input[type=file]{display:none}
audio{width:100%;margin:0 0 16px;filter:invert(1) grayscale(1)}
.row{display:flex;align-items:center;gap:12px;margin:0 0 14px;font-size:14px}
.row span{width:110px;color:#bbb}
input[type=range]{flex:1;accent-color:#fff}
input[type=color]{width:46px;height:30px;border:1px solid #fff;background:#000;padding:0}
.m{margin:0 0 10px}
.m div{font-size:13px;color:#bbb;margin-bottom:4px}
.m i{display:block;height:10px;border:1px solid #fff}
.m b{display:block;height:100%;width:0;background:#fff}
a{color:#888;font-size:13px;display:block;text-align:center;margin-top:22px}
#nm{color:#fff;font-size:13px;margin:0 0 12px;min-height:16px}
</style></head><body>
<h1>React to a song</h1>
<p>Pick an mp3 (or any audio file). Your browser plays it and splits it into drums, instruments and cymbals, and sends only those three numbers to the bar. The song itself never goes to the PopStatus. Keep this tab open and in front while it plays.</p>
<label class="f" id="drop">Choose a song<input type="file" id="f" accept="audio/*"></label>
<div id="nm"></div>
<audio id="a" controls></audio>
<div class="m"><div>Left: drums and bass</div><i><b id="m0"></b></i></div>
<div class="m"><div>Middle: guitar, keys, vocals</div><i><b id="m1"></b></i></div>
<div class="m"><div>Right: hi-hats and cymbals</div><i><b id="m2"></b></i></div>
<div class="row" style="margin-top:18px"><span>Bass colour</span><input type="color" id="c1" value="#ff3000"></div>
<div class="row"><span>Treble colour</span><input type="color" id="c2" value="#00a0ff"></div>
<div class="row"><span>Three in one</span><input type="checkbox" id="tri"><small style="color:#999;font-size:12px">left = bass, middle = mids, right = highs, using your Three in one effects</small></div>
<div class="row"><span>Lights</span><input type="range" id="br" min="5" max="100" value="100"></div>
<div class="row"><span>Sensitivity</span><input type="range" id="sens" min="30" max="200" value="100"></div>
<div class="row"><span>Sound here</span><input type="checkbox" id="snd" checked><input type="range" id="vol" min="0" max="100" value="80"></div>
<a href="/">All settings</a>
<script>
const $=id=>document.getElementById(id);
let ctx,an,gain,bins,fx=-1,last=0,inflight=false,pv=0;
const pk=[1,1,1],lw=[0,0,0],lv=[0,0,0],R=[[40,250],[250,2500],[2500,10000]];
fetch('/api/meta').then(r=>r.json()).then(m=>{fx=m.effects.indexOf('Live band');});
function load(f){if(!f)return;$('a').src=URL.createObjectURL(f);$('nm').textContent=f.name;}
$('f').onchange=()=>load($('f').files[0]);
document.body.ondragover=e=>e.preventDefault();
document.body.ondrop=e=>{e.preventDefault();load(e.dataTransfer.files[0]);};
function setup(){
  if(ctx)return;
  ctx=new(window.AudioContext||window.webkitAudioContext)();
  an=ctx.createAnalyser();an.fftSize=2048;an.smoothingTimeConstant=0.45;
  const src=ctx.createMediaElementSource($('a'));gain=ctx.createGain();
  src.connect(an);src.connect(gain);gain.connect(ctx.destination);
  bins=new Uint8Array(an.frequencyBinCount);setVol();
}
function setVol(){if(gain)gain.gain.value=$('snd').checked?$('vol').value/100:0;}
$('snd').onchange=setVol;$('vol').oninput=setVol;
$('a').onplay=()=>{setup();ctx.resume();pv=0;};
['c1','c2','br'].forEach(i=>$(i).oninput=()=>{pv=0;});
async function trio(){
  const c=await (await fetch('/api/config')).json();
  const ls=c.tripleLooks.map((l,k)=>Object.assign(l,{band:k+1}));
  fetch('/api/config',{method:'POST',body:JSON.stringify({manual:true,triple:true,tripleLooks:ls,live:1})});
}
function sendLook(){
  if($('tri').checked){if(!trio.done){trio.done=1;trio();}return;}
  trio.done=0;
  if(fx<0)return;
  fetch('/api/preview',{method:'POST',body:JSON.stringify({effect:fx,c1:$('c1').value.slice(1),c2:$('c2').value.slice(1),speed:50,bright:+$('br').value})});
}
function tick(){
  const a=$('a');
  if(!ctx||a.paused||a.ended){for(let k=0;k<3;k++){lv[k]*=0.8;$('m'+k).style.width=(lv[k]*100)+'%';}return;}
  an.getByteFrequencyData(bins);
  const hz=ctx.sampleRate/an.fftSize,s=$('sens').value/100;
  for(let k=0;k<3;k++){
    const lo=Math.max(1,Math.round(R[k][0]/hz)),hi=Math.min(bins.length-1,Math.round(R[k][1]/hz));
    let t=0;for(let i=lo;i<=hi;i++)t+=bins[i];
    const v=t/(hi-lo+1);
    pk[k]=Math.max(v,pk[k]*0.997);
    lw[k]=v<lw[k]?v:lw[k]+(v-lw[k])*0.002;
    lv[k]=Math.min(1,Math.pow(Math.max(0,(v-lw[k])/(pk[k]-lw[k]+10)),1.3)*s);
    $('m'+k).style.width=(lv[k]*100)+'%';
  }
  const now=performance.now();
  if(now-pv>4000){pv=now;sendLook();}
  if(now-last>33&&!inflight){
    last=now;inflight=true;
    fetch('/api/bands',{method:'POST',body:lv.map(x=>Math.round(x*255)).join(',')}).catch(()=>{}).finally(()=>{inflight=false;});
  }
}
setInterval(tick,33);
</script></body></html>)HTML";
