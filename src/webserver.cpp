#include <Arduino.h>
#include "webserver.h"
#include "config.h"
#include "sysinfo.h"
#include <WebServer.h>

// ============================================================
//  webserver.cpp
//
//  Страница хранится в PROGMEM одним куском и отдаётся через
//  send_P() — раньше HTML на ~6 КБ собирался через String при
//  КАЖДОМ запросе, что дробило кучу и грело чип впустую.
//  JSON собирается snprintf'ом в статический буфер.
// ============================================================

static WebServer    server(80);
static SensorData*  _data = nullptr;
static BatteryData* _bat  = nullptr;

// ── HTML/CSS/JS страницы ──────────────────────────────────────
static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="ru"><head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Метеостанция</title>
<style>
:root{
  --bg:#0b1120;--card:#141e33;--card2:#182338;--border:#26334d;
  --txt:#e2e8f0;--mut:#5b6b85;--mut2:#8b9bb8;
  --t:#fb923c;--p:#38bdf8;--a:#a78bfa;--q:#60a5fa;--d:#f472b6;--f:#facc15;
  --ok:#4ade80;--warn:#facc15;--bad:#f87171;
}
*{box-sizing:border-box;margin:0;padding:0}
body{
  font-family:system-ui,'Segoe UI',sans-serif;color:var(--txt);min-height:100vh;
  background:radial-gradient(900px 480px at 50% -160px,#1a2947 0%,var(--bg) 65%) fixed;
  display:flex;flex-direction:column;align-items:center;padding:30px 16px 20px;
}
header{display:flex;align-items:center;gap:10px;margin-bottom:26px}
h1{font-size:.95rem;font-weight:700;letter-spacing:.22em;color:#94a3b8;text-transform:uppercase}
.dot{width:8px;height:8px;border-radius:50%;background:var(--ok);animation:bk 2s ease-in-out infinite}
.dot.off{background:var(--bad);animation:none}
@keyframes bk{0%,100%{opacity:1}50%{opacity:.25}}
.wrap{width:100%;max-width:760px}
.sec{font-size:.66rem;font-weight:700;letter-spacing:.16em;color:var(--mut);
  text-transform:uppercase;margin:26px 2px 12px;display:flex;align-items:center;gap:10px}
.sec:first-of-type{margin-top:0}
.sec::after{content:'';flex:1;height:1px;background:linear-gradient(90deg,var(--border),transparent)}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:14px}
.card{background:linear-gradient(180deg,var(--card2),var(--card));border:1px solid var(--border);
  border-radius:16px;padding:24px 18px 20px;text-align:center;
  transition:transform .2s,border-color .2s}
.card:hover{transform:translateY(-2px);border-color:#38507a}
.icon{font-size:2rem;margin-bottom:8px}
.lbl{font-size:.68rem;color:var(--mut2);text-transform:uppercase;letter-spacing:.1em;margin-bottom:10px}
.val{font-family:ui-monospace,'Cascadia Mono','JetBrains Mono',Consolas,monospace;
  font-size:2.5rem;font-weight:700;line-height:1;white-space:nowrap;font-variant-numeric:tabular-nums}
.unit{font-size:1rem;color:var(--mut2);margin-left:3px;font-weight:400}
.sub{font-size:.82rem;color:var(--mut2);margin-top:9px;font-variant-numeric:tabular-nums}
.ct{color:var(--t)}.cp{color:var(--p)}.ca{color:var(--a)}
.cq{color:var(--q)}.cd{color:var(--d)}.cf{color:var(--f)}
.fore-val{font-size:1.35rem;font-weight:700;margin-top:6px}
.bok{color:var(--ok)}.bmid{color:var(--warn)}.blow{color:var(--bad)}
.cbar{background:#0b1120;border-radius:99px;height:6px;width:70%;margin:12px auto 0;overflow:hidden}
.cbar>span{display:block;height:100%;border-radius:99px;background:var(--ok);transition:width .6s,background .6s}
.tbl{background:linear-gradient(180deg,var(--card2),var(--card));border-radius:16px;
  border:1px solid var(--border);overflow:hidden}
.row{display:flex;justify-content:space-between;align-items:center;
  padding:13px 18px;border-bottom:1px solid #0d1526;gap:16px}
.row:last-child{border:none}
.k{color:var(--mut);font-size:.8rem;flex-shrink:0}
.rv{display:flex;align-items:center;justify-content:flex-end;gap:12px;font-weight:600;
  font-size:.86rem;font-variant-numeric:tabular-nums}
.bw{background:#0b1120;border-radius:99px;height:6px;width:100px;flex-shrink:0;overflow:hidden}
.bar{display:block;height:100%;border-radius:99px;transition:width .6s ease}
.bar-b{background:var(--p)}.bar-g{background:var(--ok)}.bar-o{background:var(--t)}
.tu{color:var(--ok)}.td{color:var(--bad)}.te{color:var(--mut2)}
.footer{margin-top:24px;font-size:.7rem;color:#3b4a66;text-align:center}
.err{color:var(--bad)}
@media(prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style></head><body>
<header><span class="dot" id="dot"></span><h1>Метеостанция</h1></header>
<div class="wrap">

<div class="sec">Погода</div>
<div class="grid">
  <div class="card"><div class="icon">🌡️</div><div class="lbl">Температура</div>
    <div class="val ct" id="temp">–<span class="unit">°C</span></div></div>
  <div class="card"><div class="icon">🌊</div><div class="lbl">Давление</div>
    <div class="val cp" id="pres">–<span class="unit">гПа</span></div>
    <div class="sub" id="mmhg">–</div></div>
  <div class="card"><div class="icon">⛰️</div><div class="lbl">Высота</div>
    <div class="val ca" id="alt">–<span class="unit">м</span></div></div>
  <div class="card"><div class="icon">📊</div><div class="lbl">QNH</div>
    <div class="val cq" id="qnh">–<span class="unit">гПа</span></div></div>
  <div class="card"><div class="icon">💨</div><div class="lbl">Плотность воздуха</div>
    <div class="val cd" id="dens">–</div><div class="sub">кг/м³</div></div>
  <div class="card"><div class="icon cf" id="ficon">❓</div><div class="lbl">Прогноз</div>
    <div class="fore-val" id="fore">–</div><div class="sub" id="trend">–</div></div>
</div>

<div class="sec">Питание</div>
<div class="grid">
  <div class="card"><div class="icon" id="bicon">🔋</div><div class="lbl">Батарея 18650</div>
    <div class="val" id="batt">–</div>
    <div class="sub" id="bvolt">–</div>
    <div class="cbar"><span id="bbar" style="width:0%"></span></div></div>
</div>

<div class="sec">Система</div>
<div class="tbl">
  <div class="row"><span class="k">Чип / CPU</span>
    <span class="rv"><span id="ctemp">–</span>&nbsp;·&nbsp;<span id="cpu">–</span></span></div>
  <div class="row"><span class="k">Загрузка CPU</span>
    <span class="rv"><span id="cpuload">–</span>
    <span class="bw"><span class="bar bar-o" id="cbar" style="width:0%"></span></span></span></div>
  <div class="row"><span class="k">Память (heap)</span>
    <span class="rv"><span id="heap">–</span>
    <span class="bw"><span class="bar bar-b" id="hbar" style="width:0%"></span></span></span></div>
  <div class="row"><span class="k">Аптайм</span><span class="rv" id="up">–</span></div>
  <div class="row"><span class="k">SSID</span><span class="rv" id="ssid">–</span></div>
  <div class="row"><span class="k">IP</span><span class="rv" id="ip">–</span></div>
  <div class="row"><span class="k">MAC</span><span class="rv" style="font-size:.74rem" id="mac">–</span></div>
  <div class="row"><span class="k">WiFi RSSI</span>
    <span class="rv"><span id="rssi">–</span>
    <span class="bw"><span class="bar bar-g" id="rbar" style="width:0%"></span></span></span></div>
  <div class="row"><span class="k">Качество сигнала</span><span class="rv" id="rssiQ">–</span></div>
</div>

<div class="footer">ESP32-C6-Zero · BMP280 · <span id="ts">–</span></div>
</div>

<script>
var REFRESH=10000; // держать в синхроне с SENSOR_INTERVAL_MS в config.h
function $(i){return document.getElementById(i)}
function fmt(n,d){return(n===null||isNaN(n))?'<span class="err">–</span>':parseFloat(n).toFixed(d)}
function uptime(s){
  var d=Math.floor(s/86400),h=Math.floor(s%86400/3600),
      m=Math.floor(s%3600/60),sc=s%60;
  return(d?d+'д ':'')+h+'ч '+String(m).padStart(2,'0')+'м '+String(sc).padStart(2,'0')+'с';
}
function setBar(id,pct){var e=$(id);if(e)e.style.width=Math.min(100,Math.max(0,pct))+'%'}

function load(){fetch('/api/data').then(r=>r.json()).then(d=>{
  $('dot').classList.remove('off');

  if(d.weather&&d.weather.valid){var w=d.weather;
    $('temp').innerHTML=fmt(w.temperature,1)+'<span class="unit">°C</span>';
    $('pres').innerHTML=fmt(w.pressure,1)+'<span class="unit"> гПа</span>';
    $('mmhg').textContent=fmt(w.pressure_mmhg,1)+' мм.рт.ст.';
    $('alt').innerHTML=fmt(w.altitude,0)+'<span class="unit"> м</span>';
    $('qnh').innerHTML=fmt(w.qnh,1)+'<span class="unit"> гПа</span>';
    $('dens').textContent=fmt(w.air_density,4);
    var tr=parseFloat(w.trend),
        tc=tr>0.05?'tu':tr<-0.05?'td':'te',
        ta=tr>0.05?'▲ +':tr<-0.05?'▼ −':'→ ';
    $('trend').innerHTML='<span class="'+tc+'">'+ta+fmt(Math.abs(tr),2)+' гПа/ч</span>';
    $('ficon').textContent=w.forecast_emoji;
    $('fore').textContent=w.forecast_text;
  }

  if(d.battery&&d.battery.valid){var b=d.battery,
      cls=b.percent>50?'bok':b.percent>20?'bmid':'blow',
      col=b.percent>50?'var(--ok)':b.percent>20?'var(--warn)':'var(--bad)';
    $('bicon').textContent=b.percent>20?'🔋':'🪫';
    $('batt').innerHTML='<span class="'+cls+'">'+b.percent+'<span class="unit">%</span></span>';
    $('bvolt').textContent=b.voltage.toFixed(2)+' В'+(b.low?' · разряжена!':'');
    setBar('bbar',b.percent);$('bbar').style.background=col;
  }else{
    $('bicon').textContent='🔌';
    $('batt').innerHTML='<span style="font-size:1.5rem;color:var(--mut2)">USB</span>';
    $('bvolt').textContent='АКБ не подключена';
    setBar('bbar',0);
  }

  if(d.system){var s=d.system;
    $('ctemp').textContent=fmt(s.chip_temp,1)+'°C';
    $('cpu').textContent=s.cpu_mhz+' МГц';
    $('cpuload').textContent=s.cpu_load+'%';setBar('cbar',s.cpu_load);
    $('heap').textContent=Math.round(s.free_heap/1024)+' кБ ('+s.heap_used_pct+'%)';
    setBar('hbar',s.heap_used_pct);
    $('up').textContent=uptime(s.uptime_s);
    $('ssid').textContent=s.ssid;$('ip').textContent=s.ip;$('mac').textContent=s.mac;
    $('rssi').textContent=s.rssi+' dBm ('+s.rssi_pct+'%)';setBar('rbar',s.rssi_pct);
    $('rssiQ').textContent=s.rssi_quality;
  }
  $('ts').textContent=new Date().toLocaleTimeString('ru');
}).catch(()=>{$('dot').classList.add('off')})}

load();setInterval(load,REFRESH);
</script></body></html>
)HTML";

// ── JSON API ──────────────────────────────────────────────────
static char _json[896];

static void buildJson() {
    SysInfo sys = sysInfoRead();
    size_t n = 0, cap = sizeof(_json);

    n += snprintf(_json + n, cap - n, "{\"weather\":{");
    if (_data && _data->valid) {
        n += snprintf(_json + n, cap - n,
            "\"valid\":true,"
            "\"temperature\":%.2f,\"pressure\":%.2f,\"pressure_mmhg\":%.2f,"
            "\"altitude\":%.1f,\"qnh\":%.2f,\"air_density\":%.4f,"
            "\"trend\":%.3f,"
            "\"forecast_text\":\"%s\",\"forecast_emoji\":\"%s\"",
            _data->temperature, _data->pressure, _data->pressureMmHg,
            _data->altitude, _data->pressureQnh, _data->airDensity,
            _data->pressureTrend,
            forecastText(_data->forecastIcon), forecastEmoji(_data->forecastIcon));
    } else {
        n += snprintf(_json + n, cap - n, "\"valid\":false");
    }

    n += snprintf(_json + n, cap - n, "},\"battery\":{");
    if (_bat && _bat->valid) {
        n += snprintf(_json + n, cap - n,
            "\"valid\":true,\"voltage\":%.2f,\"percent\":%u,\"low\":%s",
            _bat->voltage, _bat->percent, _bat->low ? "true" : "false");
    } else {
        n += snprintf(_json + n, cap - n, "\"valid\":false");
    }

    n += snprintf(_json + n, cap - n,
        "},\"system\":{"
        "\"chip_temp\":%.1f,\"cpu_mhz\":%lu,\"cpu_load\":%u,"
        "\"free_heap\":%lu,\"total_heap\":%lu,\"heap_used_pct\":%u,"
        "\"rssi\":%ld,\"rssi_pct\":%u,\"rssi_quality\":\"%s\","
        "\"ssid\":\"%s\",\"ip\":\"%s\",\"mac\":\"%s\",\"uptime_s\":%lu}}",
        sys.chipTempC, (unsigned long)sys.cpuFreqMHz, sys.cpuLoadPct,
        (unsigned long)sys.freeHeap, (unsigned long)sys.totalHeap, sys.heapUsedPct,
        (long)sys.rssi, sys.rssiPct, rssiQuality(sys.rssi),
        sys.ssid.c_str(), sys.ip.c_str(), sys.mac.c_str(),
        (unsigned long)sys.uptimeS);
}

// ── Хендлеры ──────────────────────────────────────────────────
static void handleRoot() {
    server.send_P(200, "text/html; charset=utf-8", PAGE);
}
static void handleApi() {
    buildJson();
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Cache-Control", "no-cache");
    server.send(200, "application/json; charset=utf-8", _json);
}
static void handleFavicon()  { server.send(204); }
static void handleNotFound() { server.send(404, "text/plain", "Not found"); }

void webServerInit(SensorData* dataPtr, BatteryData* batPtr) {
    _data = dataPtr;
    _bat  = batPtr;
    server.on("/",            HTTP_GET, handleRoot);
    server.on("/api/data",    HTTP_GET, handleApi);
    server.on("/favicon.ico", HTTP_GET, handleFavicon);
    server.onNotFound(handleNotFound);
    server.begin();
    Serial.println("[HTTP] Server started on port 80");
    Serial.printf("[HTTP] http://%s.local\n", DEVICE_HOSTNAME);
}

void webServerHandle() { server.handleClient(); }
