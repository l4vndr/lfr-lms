#pragma once

#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>C-BOT ESP32-S3</title>
<style>
body{font-family:monospace;background:#101418;color:#e6edf3;margin:16px;max-width:620px}
h2{color:#39d0c3;margin:0 0 12px} .card{background:#1b2229;border:1px solid #2c3742;border-radius:8px;padding:12px;margin:10px 0}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:8px} label{display:flex;flex-direction:column;font-size:12px;color:#9fb0c0}
input{background:#0d1117;color:#e6edf3;border:1px solid #30404f;border-radius:5px;padding:6px;font-family:monospace}
button{background:#39d0c3;color:#081014;border:0;border-radius:6px;padding:10px 16px;font-weight:700;cursor:pointer;margin-top:10px}
pre{white-space:pre-wrap;font-size:12px;line-height:1.45;margin:0}
.bar{height:12px;background:#0d1117;border-radius:6px;overflow:hidden;position:relative;margin:6px 0}
.bar>i{display:block;height:100%;background:#39d0c3;width:50%}
.ok{color:#5ee08a}.warn{color:#ffb454}.bad{color:#ff6b6b}
</style></head><body>
<h2>C-BOT &middot; ESP32-S3 Telemetry &amp; PID Tuning</h2>
<div class="card"><div id="stat">Connecting...</div><div class="bar"><i id="pbar"></i></div><pre id="live">waiting for telemetry...</pre></div>
<div class="card"><div class="grid">
<label>KP <input id="f_kp" type="number" step="0.005" min="0" max="5"></label>
<label>KI <input id="f_ki" type="number" step="0.005" min="0" max="5"></label>
<label>KD <input id="f_kd" type="number" step="0.05" min="0" max="50"></label>
<label>SPEED <input id="f_speed" type="number" step="5" min="0" max="255"></label>
<label>GYRO BLEND (0-1) <input id="f_gb" type="number" step="0.05" min="0" max="1"></label>
<label>GYRO SCALE <input id="f_gs" type="number" step="0.01" min="0" max="5"></label>
</div><button onclick="applyTune()">Apply PID / Gyro Tuning</button> <span id="msg"></span></div>
<script>
var loaded=false;
function setText(id,t){document.getElementById(id).textContent=t;}
async function poll(){
  try{
    var r=await fetch('/api/status'); var j=await r.json();
    if(!loaded){
      loaded=true;
      document.getElementById('f_kp').value=j.kp;
      document.getElementById('f_ki').value=j.ki;
      document.getElementById('f_kd').value=j.kd;
      document.getElementById('f_speed').value=j.speed;
      document.getElementById('f_gb').value=j.gyro_blend;
      document.getElementById('f_gs').value=j.gyro_scale;
    }
    var names={0:'IDLE',1:'CALIBRATING',2:'OPEN LOOP',3:'LFR',4:'MAZE LINE'};
    var apps={0:'MENU',1:'LFR',2:'LMS'};
    var mode=names[j.mode]||j.mode;
    var html='<span class="'+(j.gyro?'ok':'warn')+'">App: '+apps[j.app]+' | Control: '+mode+' | Gyro: '+(j.gyro?'OK':'NO GYRO')+'</span>';
    setText('stat','');
    document.getElementById('stat').innerHTML=html;
    document.getElementById('pbar').style.width=Math.max(0,Math.min(100,j.pos*100/15000))+'%';
    setText('live',
      'POS: '+j.pos+' / 15000   MASK: 0x'+j.mask.toString(16).toUpperCase().padStart(4,'0')+'\n'+
      'YAW RATE: '+j.yaw.toFixed(1)+' dps   INTEGRAL: '+j.integral.toFixed(0)+'\n'+
      'MOTORS: L='+j.left+' R='+j.right+'   CAL: '+(j.caldone?'DONE':'no')+'\n'+
      'PID: KP='+j.kp.toFixed(3)+' KI='+j.ki.toFixed(3)+' KD='+j.kd.toFixed(3)+' SPD='+j.speed+'\n'+
      'GYRO: blend='+j.gyro_blend.toFixed(2)+' scale='+j.gyro_scale.toFixed(2)+'\n'+
      'LOOP: '+j.loop_hz.toFixed(1)+' Hz   max='+j.loop_us_max+' us   overruns='+j.overruns+'\n'+
      'IR: '+j.values.join(' ')+'\n'+
      'UPTIME: '+(j.uptime_ms/1000).toFixed(1)+' s   RSSI: '+j.rssi+' dBm   HEAP: '+j.heap);
  }catch(e){setText('stat','No telemetry connection');}
}
async function applyTune(){
  try{
    var q='kp='+document.getElementById('f_kp').value+
      '&ki='+document.getElementById('f_ki').value+
      '&kd='+document.getElementById('f_kd').value+
      '&speed='+document.getElementById('f_speed').value+
      '&gyro_blend='+document.getElementById('f_gb').value+
      '&gyro_scale='+document.getElementById('f_gs').value;
    var r=await fetch('/api/tune?'+q); var j=await r.json();
    setText('msg',j.ok?'Tuning applied':'Tuning failed');
    poll();
  }catch(e){setText('msg','Request failed');}
}
setInterval(poll,250); poll();
</script></body></html>
)HTML";
