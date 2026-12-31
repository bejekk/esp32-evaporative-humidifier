#pragma once
#include <pgmspace.h>

static const char MANIFEST_JSON[] PROGMEM = R"rawliteral({
  "name": "Evaporative Humidifier",
  "short_name": "Humidifier",
  "start_url": "/",
  "display": "standalone",
  "background_color": "#0b1120",
  "theme_color": "#0b1120"
})rawliteral";

static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#0b1120">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<link rel="manifest" href="/manifest.json">
<title>Evaporative Humidifier</title>
<style>
:root{
  --bg:#0b1120;--card:#111c33;--card2:#162340;--border:#1e3054;
  --text:#e2e8f0;--muted:#94a3b8;--accent:#38bdf8;--accent2:#22d3ee;
  --ok:#34d399;--warn:#fbbf24;--err:#f87171;--purple:#a78bfa;
}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
body{
  font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;
  background:radial-gradient(circle at top,#132240 0%,var(--bg) 55%);
  color:var(--text);min-height:100vh;padding:16px 14px 32px;
}
.wrap{max-width:540px;margin:0 auto;display:flex;flex-direction:column;gap:14px}
.header{display:flex;align-items:center;justify-content:space-between;gap:10px}
.title h1{font-size:1.25rem;font-weight:700;letter-spacing:-.02em}
.sub{font-size:.78rem;color:var(--muted);margin-top:2px;display:flex;align-items:center;gap:6px;flex-wrap:wrap}
.dot{width:8px;height:8px;border-radius:50%;display:inline-block;background:var(--muted)}
.dot.ok{background:var(--ok);box-shadow:0 0 8px var(--ok)}
.dot.warn{background:var(--warn)}
.dot.err{background:var(--err)}
.pwr{
  width:54px;height:54px;border-radius:50%;border:2px solid var(--border);
  background:var(--card);color:var(--muted);cursor:pointer;
  display:flex;align-items:center;justify-content:center;transition:.2s;flex-shrink:0;
}
.pwr.on{
  border-color:var(--accent);color:#fff;
  background:linear-gradient(135deg,#0284c7,#06b6d4);
  box-shadow:0 0 20px rgba(56,189,248,.45);
}
.pwr svg{width:24px;height:24px}
.banner{
  padding:10px 12px;border-radius:12px;font-size:.83rem;display:none;
  border:1px solid;line-height:1.35;
}
.banner.warn{display:block;background:rgba(251,191,36,.12);border-color:rgba(251,191,36,.4);color:#fde68a}
.banner.err{display:block;background:rgba(248,113,113,.12);border-color:rgba(248,113,113,.4);color:#fecaca}
.card{
  background:var(--card);border:1px solid var(--border);
  border-radius:18px;padding:16px;
}
.hero{display:grid;grid-template-columns:1.15fr 1fr;gap:12px;align-items:center}
.hum-val{font-size:3.1rem;font-weight:800;line-height:1;letter-spacing:-.03em;color:#fff}
.hum-val span{font-size:1.4rem;font-weight:600;color:var(--accent)}
.badges{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
.badge{
  font-size:.72rem;font-weight:600;padding:3px 9px;border-radius:999px;
  background:var(--card2);border:1px solid var(--border);color:var(--muted);
}
.badge.ok{color:var(--ok);border-color:rgba(52,211,153,.35);background:rgba(52,211,153,.1)}
.badge.dry{color:var(--warn);border-color:rgba(251,191,36,.35);background:rgba(251,191,36,.1)}
.badge.wet{color:var(--accent);border-color:rgba(56,189,248,.35);background:rgba(56,189,248,.1)}
.badge.active{color:#fff;background:rgba(14,165,233,.28);border-color:var(--accent)}
.badge.night{color:var(--purple);border-color:rgba(167,139,250,.4);background:rgba(167,139,250,.12)}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.stat{background:var(--card2);border:1px solid var(--border);border-radius:12px;padding:9px 10px}
.stat .k{font-size:.7rem;color:var(--muted);text-transform:uppercase;letter-spacing:.04em}
.stat .v{font-size:1.05rem;font-weight:700;margin-top:3px}
.stat .s{font-size:.7rem;color:var(--muted);margin-top:1px}
.sensor-bar{
  margin-top:12px;padding-top:10px;border-top:1px solid var(--border);
  display:flex;align-items:center;justify-content:space-between;gap:8px;
  font-size:.78rem;color:var(--muted);flex-wrap:wrap;
}
.btn-sm{
  background:var(--card2);border:1px solid var(--border);color:var(--text);
  padding:5px 10px;border-radius:9px;font-size:.76rem;font-weight:600;cursor:pointer;
}
.btn-sm:active{transform:scale(.97)}
.btn-sm:disabled{opacity:.5;cursor:wait}
.tabs{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-bottom:14px}
.tab{
  padding:10px;border-radius:12px;border:1px solid var(--border);
  background:var(--card2);color:var(--muted);font-weight:700;font-size:.88rem;cursor:pointer;
}
.tab.active{
  background:rgba(56,189,248,.16);border-color:var(--accent);color:#fff;
}
.ctrl{margin-bottom:14px}
.ctrl:last-child{margin-bottom:0}
.ctrl-head{display:flex;justify-content:space-between;align-items:baseline;margin-bottom:6px;font-size:.86rem}
.ctrl-head strong{color:var(--accent);font-size:.96rem}
input[type=range]{
  width:100%;height:8px;border-radius:999px;background:#1e293b;
  outline:none;-webkit-appearance:none;appearance:none;
}
input[type=range]::-webkit-slider-thumb{
  -webkit-appearance:none;width:22px;height:22px;border-radius:50%;
  background:var(--accent);border:2px solid #fff;cursor:pointer;
  box-shadow:0 0 10px rgba(56,189,248,.5);
}
.hyst-info{
  font-size:.78rem;color:var(--muted);background:var(--card2);
  border:1px solid var(--border);border-radius:10px;padding:8px 10px;
  display:flex;justify-content:space-between;margin-top:6px;
}
.presets{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-top:8px}
.chip{
  padding:8px 4px;border-radius:10px;border:1px solid var(--border);
  background:var(--card2);color:var(--text);font-size:.78rem;font-weight:600;cursor:pointer;
}
.chip.active{border-color:var(--accent);background:rgba(56,189,248,.18);color:#fff}
.row{display:flex;align-items:center;justify-content:space-between;gap:10px}
.switch{position:relative;width:48px;height:26px;flex-shrink:0}
.switch input{opacity:0;width:0;height:0}
.slider{
  position:absolute;inset:0;background:#1e293b;border:1px solid var(--border);
  border-radius:999px;cursor:pointer;transition:.2s;
}
.slider:before{
  content:"";position:absolute;width:18px;height:18px;left:3px;top:3px;
  background:#cbd5e1;border-radius:50%;transition:.2s;
}
.switch input:checked+.slider{background:rgba(167,139,250,.35);border-color:var(--purple)}
.switch input:checked+.slider:before{transform:translateX(22px);background:#fff}
.sec-title{font-size:.82rem;font-weight:700;color:var(--muted);text-transform:uppercase;letter-spacing:.05em;margin-bottom:10px}
.bar-bg{height:8px;border-radius:999px;background:#1e293b;overflow:hidden;margin:8px 0}
.bar-fill{height:100%;border-radius:999px;background:linear-gradient(90deg,var(--ok),var(--accent));transition:width .3s}
.chart-box{width:100%;height:150px;position:relative}
.chart-box svg{width:100%;height:100%;display:block}
.legend{display:flex;gap:14px;font-size:.75rem;color:var(--muted);margin-top:6px}
.legend span::before{content:"";display:inline-block;width:10px;height:3px;margin-right:5px;vertical-align:middle;border-radius:2px}
.legend .l-hum::before{background:var(--accent)}
.legend .l-tmp::before{background:var(--warn)}
.footer{font-size:.73rem;color:var(--muted);text-align:center;line-height:1.5;padding-top:4px}
.footer a{color:var(--accent);text-decoration:none}
.hidden{display:none}
</style>
</head>
<body>
<div class="wrap">
  <div class="header">
    <div class="title">
      <h1>Evaporative Humidifier</h1>
      <div class="sub">
        <span class="dot" id="connDot"></span>
        <span id="connText">Connecting...</span>
      </div>
    </div>
    <button class="pwr" id="btnPower" title="Power On / Off">
      <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round">
        <path d="M12 3v9"/><path d="M18.36 6.64a9 9 0 1 1-12.73 0"/>
      </svg>
    </button>
  </div>

  <div id="warnBanner" class="banner"></div>

  <div class="card">
    <div class="hero">
      <div>
        <div class="hum-val" id="humVal">--<span>%</span></div>
        <div class="badges">
          <span class="badge" id="comfortBadge">No data</span>
          <span class="badge" id="workBadge">Off</span>
          <span class="badge night hidden" id="nightBadge">Night</span>
        </div>
      </div>
      <div class="stats">
        <div class="stat">
          <div class="k">Temperature</div>
          <div class="v" id="tempVal">-- °C</div>
          <div class="s" id="dewVal">Dew: -- °C</div>
        </div>
        <div class="stat">
          <div class="k">Fan</div>
          <div class="v" id="rpmVal">0 RPM</div>
          <div class="s" id="pwmVal">PWM: 0%</div>
        </div>
      </div>
    </div>
    <div class="sensor-bar">
      <span id="sensorInfo">Xiaomi BLE: waiting...</span>
      <button class="btn-sm" id="btnPoll">Refresh sensor</button>
    </div>
    <div class="sensor-bar" style="margin-top:8px">
      <span id="bmeInfo">BME280 (local): waiting...</span>
      <select id="selSource" class="btn-sm" style="padding:4px 8px">
        <option value="auto">Source: Auto (Xiaomi → BME)</option>
        <option value="xiaomi">Source: Xiaomi BLE</option>
        <option value="bme280">Source: BME280</option>
      </select>
    </div>
  </div>

  <div class="card">
    <div class="tabs">
      <button class="tab" id="tabAuto">AUTO (Hysteresis)</button>
      <button class="tab" id="tabManual">MANUAL (PWM)</button>
    </div>

    <div id="panelAuto">
      <div class="ctrl">
        <div class="ctrl-head">
          <span>Target humidity</span>
          <strong id="lblTarget">50%</strong>
        </div>
        <input type="range" id="rngTarget" min="30" max="80" step="1" value="50">
      </div>
      <div class="ctrl">
        <div class="ctrl-head">
          <span>Hysteresis (±)</span>
          <strong id="lblHyst">±2%</strong>
        </div>
        <input type="range" id="rngHyst" min="1" max="10" step="1" value="2">
        <div class="hyst-info">
          <span>Turn on at: <strong id="lblLow">≤ 48%</strong></span>
          <span>Turn off at: <strong id="lblHigh">≥ 52%</strong></span>
        </div>
      </div>
      <div class="ctrl">
        <div class="ctrl-head">
          <span>Fan speed in AUTO</span>
          <strong id="lblAutoPwm">75%</strong>
        </div>
        <input type="range" id="rngAutoPwm" min="20" max="100" step="5" value="75">
      </div>
    </div>

    <div id="panelManual" class="hidden">
      <div class="ctrl">
        <div class="ctrl-head">
          <span>Fan speed (PWM)</span>
          <strong id="lblManualPwm">50%</strong>
        </div>
        <input type="range" id="rngManualPwm" min="0" max="100" step="5" value="50">
        <div class="presets">
          <button class="chip" data-pwm="0">Stop 0%</button>
          <button class="chip" data-pwm="30">Quiet 30%</button>
          <button class="chip" data-pwm="60">Med 60%</button>
          <button class="chip" data-pwm="100">Turbo 100%</button>
        </div>
      </div>
    </div>
  </div>

  <div class="card">
    <div class="sec-title">Night Mode &amp; Timer</div>
    <div class="row" style="margin-bottom:10px">
      <div>
        <div style="font-weight:600;font-size:.9rem">Night mode (quiet)</div>
        <div style="font-size:.76rem;color:var(--muted)">Caps maximum fan PWM speed</div>
      </div>
      <label class="switch">
        <input type="checkbox" id="chkNight">
        <span class="slider"></span>
      </label>
    </div>
    <div class="ctrl" style="margin-bottom:14px">
      <div class="ctrl-head">
        <span>Night mode PWM limit</span>
        <strong id="lblNightMax">35%</strong>
      </div>
      <input type="range" id="rngNightMax" min="20" max="60" step="5" value="35">
    </div>
    <div class="ctrl-head">
      <span>Shutoff timer</span>
      <strong id="lblTimer">Off</strong>
    </div>
    <div class="presets" style="grid-template-columns:repeat(5,1fr)">
      <button class="chip" data-timer="0">Off</button>
      <button class="chip" data-timer="60">1h</button>
      <button class="chip" data-timer="120">2h</button>
      <button class="chip" data-timer="240">4h</button>
      <button class="chip" data-timer="480">8h</button>
    </div>
  </div>

  <div class="card">
    <div class="row" style="margin-bottom:8px">
      <div class="sec-title" style="margin-bottom:0">Measurement History</div>
      <select id="selChartSrc" class="btn-sm" style="padding:3px 8px">
        <option value="active">Active sensor</option>
        <option value="xiaomi">Xiaomi BLE</option>
        <option value="bme280">BME280 (I2C)</option>
      </select>
    </div>
    <div class="chart-box" id="chartBox">
      <svg viewBox="0 0 320 130" preserveAspectRatio="none" id="chartSvg"></svg>
    </div>
    <div class="legend">
      <span class="l-hum">Humidity (%)</span>
      <span class="l-tmp">Temperature (°C)</span>
      <span id="histCount" style="margin-left:auto">0 pts</span>
    </div>
  </div>

  <div class="card">
    <div class="row">
      <div>
        <div class="sec-title" style="margin-bottom:2px">Evaporative Wick / Filter</div>
        <div style="font-size:.82rem;color:var(--muted)" id="filterText">0.0 / 100 h runtime</div>
      </div>
      <button class="btn-sm" id="btnResetFilter">Reset counter</button>
    </div>
    <div class="bar-bg"><div class="bar-fill" id="filterBar" style="width:0%"></div></div>
  </div>

  <div class="footer" id="footerInfo">
    JSON API: <a href="/api/status" target="_blank">/api/status</a> · <a href="/update">OTA Update</a>
  </div>
</div>

<script>
const $ = id => document.getElementById(id);
let dragging = false;
let state = null;

async function postControl(params) {
  const body = new URLSearchParams(params);
  try {
    const r = await fetch('/api/control', { method:'POST', body });
    if (r.ok) {
      const data = await r.json();
      render(data);
    }
  } catch (e) { console.error(e); }
}

function fmtTime(sec) {
  sec = Math.max(0, Math.floor(sec));
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  const s = sec % 60;
  if (h > 0) return `${h}h ${String(m).padStart(2,'0')}m`;
  if (m > 0) return `${m}m ${String(s).padStart(2,'0')}s`;
  return `${s}s`;
}

function drawChart(hist) {
  const svg = $('chartSvg');
  $('histCount').textContent = `${hist.length} pts`;
  if (!hist || hist.length < 2) {
    svg.innerHTML = '<text x="160" y="70" fill="#64748b" font-size="12" text-anchor="middle">Collecting measurement history...</text>';
    return;
  }
  const W = 320, H = 130, padL = 28, padR = 8, padT = 10, padB = 18;
  const cw = W - padL - padR, ch = H - padT - padB;
  const hums = hist.map(p => p[0]);
  const tmps = hist.map(p => p[1]);
  const hMin = Math.max(0, Math.floor((Math.min(...hums) - 5) / 5) * 5);
  const hMax = Math.min(100, Math.ceil((Math.max(...hums) + 5) / 5) * 5);
  const hSpan = Math.max(10, hMax - hMin);
  const tMin = Math.min(...tmps) - 1;
  const tMax = Math.max(...tmps) + 1;
  const tSpan = Math.max(2, tMax - tMin);

  const ptsH = hist.map((p, i) => {
    const x = padL + (i / (hist.length - 1)) * cw;
    const y = padT + (1 - (p[0] - hMin) / hSpan) * ch;
    return `${x.toFixed(1)},${y.toFixed(1)}`;
  }).join(' ');

  const ptsT = hist.map((p, i) => {
    const x = padL + (i / (hist.length - 1)) * cw;
    const y = padT + (1 - (p[1] - tMin) / tSpan) * ch;
    return `${x.toFixed(1)},${y.toFixed(1)}`;
  }).join(' ');

  const hMid = Math.round((hMin + hMax) / 2);
  let targetLine = '';
  if (state && state.targetHumidity >= hMin && state.targetHumidity <= hMax) {
    const ty = padT + (1 - (state.targetHumidity - hMin) / hSpan) * ch;
    targetLine = `<line x1="${padL}" y1="${ty.toFixed(1)}" x2="${W-padR}" y2="${ty.toFixed(1)}" stroke="#38bdf8" stroke-opacity="0.35" stroke-dasharray="4 3"/>`;
  }

  const fmtTs = (pt, idx) => {
    if (pt.length >= 3 && pt[2] > 1700000000) {
      const d = new Date(pt[2] * 1000);
      return `${String(d.getHours()).padStart(2,'0')}:${String(d.getMinutes()).padStart(2,'0')}`;
    }
    const minsAgo = hist.length - 1 - idx;
    return minsAgo === 0 ? 'now' : `-${minsAgo}m`;
  };
  const midIdx = Math.floor((hist.length - 1) / 2);
  const tStart = fmtTs(hist[0], 0);
  const tMid = fmtTs(hist[midIdx], midIdx);
  const tEnd = fmtTs(hist[hist.length - 1], hist.length - 1);

  svg.innerHTML = `
    <line x1="${padL}" y1="${padT}" x2="${W-padR}" y2="${padT}" stroke="#1e3054" stroke-width="1"/>
    <line x1="${padL}" y1="${padT+ch/2}" x2="${W-padR}" y2="${padT+ch/2}" stroke="#1e3054" stroke-width="1"/>
    <line x1="${padL}" y1="${padT+ch}" x2="${W-padR}" y2="${padT+ch}" stroke="#1e3054" stroke-width="1"/>
    <text x="2" y="${padT+4}" fill="#64748b" font-size="9">${hMax}%</text>
    <text x="2" y="${padT+ch/2+3}" fill="#64748b" font-size="9">${hMid}%</text>
    <text x="2" y="${padT+ch+3}" fill="#64748b" font-size="9">${hMin}%</text>
    <text x="${padL}" y="${H-3}" fill="#64748b" font-size="9" text-anchor="start">${tStart}</text>
    <text x="${padL+cw/2}" y="${H-3}" fill="#64748b" font-size="9" text-anchor="middle">${tMid}</text>
    <text x="${W-padR}" y="${H-3}" fill="#64748b" font-size="9" text-anchor="end">${tEnd}</text>
    ${targetLine}
    <polyline fill="none" stroke="#fbbf24" stroke-width="1.8" stroke-opacity="0.85" points="${ptsT}"/>
    <polyline fill="none" stroke="#38bdf8" stroke-width="2.4" points="${ptsH}"/>
  `;
}

function render(d) {
  state = d;
  $('connDot').className = 'dot ok';
  $('connText').textContent = `Wi-Fi ${d.wifiRssi} dBm · ${d.ip}`;
  $('btnPower').classList.toggle('on', d.power);

  if (d.sensorOk) {
    $('humVal').innerHTML = `${d.humidity}<span>%</span>`;
    $('tempVal').textContent = `${d.tempC.toFixed(1)} °C`;
    $('dewVal').textContent = `Dew: ${d.dewPointC.toFixed(1)} °C`;
    const cb = $('comfortBadge');
    if (d.humidity < 40) { cb.textContent = 'Too dry'; cb.className = 'badge dry'; }
    else if (d.humidity <= 60) { cb.textContent = 'Optimal'; cb.className = 'badge ok'; }
    else { cb.textContent = 'Humid'; cb.className = 'badge wet'; }
  } else {
    $('humVal').innerHTML = `--<span>%</span>`;
    $('tempVal').textContent = '-- °C';
    $('dewVal').textContent = 'Dew: -- °C';
    $('comfortBadge').textContent = 'No sensor';
    $('comfortBadge').className = 'badge';
  }

  const wb = $('workBadge');
  if (!d.power) { wb.textContent = 'Off'; wb.className = 'badge'; }
  else if (d.mode === 'auto') {
    wb.textContent = d.autoActive ? 'Humidifying' : 'Standby (target OK)';
    wb.className = d.autoActive ? 'badge active' : 'badge ok';
  } else {
    wb.textContent = d.fanPwm > 0 ? 'Manual run' : 'Manual (Stop)';
    wb.className = d.fanPwm > 0 ? 'badge active' : 'badge';
  }
  $('nightBadge').classList.toggle('hidden', !d.nightMode);

  $('rpmVal').textContent = `${d.fanRpm} RPM`;
  $('pwmVal').textContent = `PWM: ${d.fanPwm}%`;

  const pollBtn = $('btnPoll');
  pollBtn.disabled = d.bleBusy;
  pollBtn.textContent = d.bleBusy ? 'Connecting...' : 'Refresh sensor';
  if (d.xiaomiOk) {
    $('sensorInfo').textContent = `Xiaomi: ${d.xiaomiTempC.toFixed(1)}°C · ${d.xiaomiHumidity}% · bat ${d.batteryPct}% (${(d.batteryMv/1000).toFixed(2)}V)`;
  } else {
    $('sensorInfo').textContent = d.bleBusy ? 'Xiaomi BLE: connecting to sensor...' : 'Xiaomi BLE: waiting for reading...';
  }
  if (d.bmeOk) {
    $('bmeInfo').textContent = `BME280 (${d.bmeAddr}): ${d.bmeTempC.toFixed(1)}°C · ${d.bmeHumidity.toFixed(1)}% · ${d.bmePressureHpa.toFixed(1)} hPa`;
  } else if (d.bmeChipId === '0x58') {
    $('bmeInfo').textContent = `I2C (${d.bmeAddr}): detected BMP280 (no humidity)`;
  } else {
    $('bmeInfo').textContent = 'BME280 (I2C): not detected';
  }
  if ($('selSource') && d.sensorSource) {
    $('selSource').value = d.sensorSource;
  }

  const wbEl = $('warnBanner');
  if (d.fanStall) {
    wbEl.className = 'banner err';
    wbEl.textContent = 'Warning: PWM is active, but fan reports 0 RPM — check fan power or blades!';
  } else if (d.sensorStale && d.power && d.mode === 'auto') {
    wbEl.className = 'banner warn';
    wbEl.textContent = 'No fresh reading from sensor (>20 min) — AUTO mode paused the fan for safety.';
  } else if (d.filterHours >= d.filterMaxHours) {
    wbEl.className = 'banner warn';
    wbEl.textContent = 'Time to clean or replace the evaporative filter wick (runtime limit reached).';
  } else {
    wbEl.className = 'banner';
  }

  const isAuto = d.mode === 'auto';
  $('tabAuto').classList.toggle('active', isAuto);
  $('tabManual').classList.toggle('active', !isAuto);
  $('panelAuto').classList.toggle('hidden', !isAuto);
  $('panelManual').classList.toggle('hidden', isAuto);

  if (!dragging) {
    $('rngTarget').value = d.targetHumidity;
    $('rngHyst').value = d.hysteresis;
    $('rngAutoPwm').value = d.autoPwm;
    $('rngManualPwm').value = d.manualPwm;
    $('rngNightMax').value = d.nightMaxPwm;
    $('chkNight').checked = d.nightMode;
    updateSliderLabels();
  }

  document.querySelectorAll('[data-pwm]').forEach(b => {
    b.classList.toggle('active', !isAuto && Number(b.dataset.pwm) === d.manualPwm);
  });

  $('lblTimer').textContent = d.timerRemainingSec > 0 ? `${fmtTime(d.timerRemainingSec)} left` : 'Off';
  document.querySelectorAll('[data-timer]').forEach(b => {
    const mins = Number(b.dataset.timer);
    b.classList.toggle('active', mins === 0 && d.timerRemainingSec === 0);
  });

  const pct = Math.min(100, (d.filterHours / d.filterMaxHours) * 100);
  $('filterText').textContent = `${d.filterHours.toFixed(1)} / ${d.filterMaxHours.toFixed(0)} h fan runtime`;
  $('filterBar').style.width = `${pct.toFixed(1)}%`;

  const chartSel = $('selChartSrc') ? $('selChartSrc').value : 'active';
  const histToDraw = chartSel === 'xiaomi' ? (d.xiaomiHistory || [])
                   : chartSel === 'bme280' ? (d.bmeHistory || [])
                   : (d.history || []);
  drawChart(histToDraw);
  $('footerInfo').innerHTML = `Uptime: ${fmtTime(d.uptimeSec)} · mDNS: <b>humidifier.local</b> · <a href="/api/status" target="_blank">API</a> · <a href="/update">OTA Update</a>`;
}

function updateSliderLabels() {
  const t = Number($('rngTarget').value);
  const h = Number($('rngHyst').value);
  $('lblTarget').textContent = `${t}%`;
  $('lblHyst').textContent = `±${h}%`;
  $('lblLow').textContent = `≤ ${Math.max(0, t - h)}%`;
  $('lblHigh').textContent = `≥ ${Math.min(100, t + h)}%`;
  $('lblAutoPwm').textContent = `${$('rngAutoPwm').value}%`;
  $('lblManualPwm').textContent = `${$('rngManualPwm').value}%`;
  $('lblNightMax').textContent = `${$('rngNightMax').value}%`;
}

['rngTarget','rngHyst','rngAutoPwm','rngManualPwm','rngNightMax'].forEach(id => {
  const el = $(id);
  el.addEventListener('pointerdown', () => dragging = true);
  el.addEventListener('input', updateSliderLabels);
  el.addEventListener('change', () => {
    dragging = false;
    const map = {
      rngTarget: { targetHumidity: el.value },
      rngHyst: { hysteresis: el.value },
      rngAutoPwm: { autoPwm: el.value },
      rngManualPwm: { manualPwm: el.value },
      rngNightMax: { nightMaxPwm: el.value }
    };
    postControl(map[id]);
  });
});

$('btnPower').onclick = () => state && postControl({ power: state.power ? 0 : 1 });
$('tabAuto').onclick = () => postControl({ mode: 'auto' });
$('tabManual').onclick = () => postControl({ mode: 'manual' });
$('chkNight').onchange = e => postControl({ nightMode: e.target.checked ? 1 : 0 });
$('selSource').onchange = e => postControl({ sensorSource: e.target.value });
$('selChartSrc').onchange = () => state && render(state);
$('btnResetFilter').onclick = () => {
  if (confirm('Reset the evaporative filter runtime counter to 0 h?')) postControl({ resetFilter: 1 });
};
$('btnPoll').onclick = async () => {
  $('btnPoll').disabled = true;
  $('btnPoll').textContent = 'Connecting...';
  try { await fetch('/api/poll', { method:'POST' }); } catch(e) {}
  refresh();
};

document.querySelectorAll('[data-pwm]').forEach(b => {
  b.onclick = () => postControl({ mode: 'manual', manualPwm: b.dataset.pwm, power: 1 });
});
document.querySelectorAll('[data-timer]').forEach(b => {
  b.onclick = () => postControl({ timerMin: b.dataset.timer });
});

async function refresh() {
  try {
    const r = await fetch('/api/status', { cache: 'no-store' });
    if (!r.ok) throw new Error('HTTP ' + r.status);
    render(await r.json());
  } catch (e) {
    $('connDot').className = 'dot err';
    $('connText').textContent = 'No connection to ESP32';
  }
}

refresh();
setInterval(refresh, 2500);
</script>
</body>
</html>
)rawliteral";

static const char UPDATE_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>OTA Update - Humidifier</title>
<style>
body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:#0b1120;color:#e2e8f0;margin:0;padding:24px 16px;display:flex;justify-content:center}
.card{max-width:440px;width:100%;background:#111c33;border:1px solid #1e3054;border-radius:18px;padding:20px}
h1{font-size:1.2rem;margin:0 0 8px}
p{font-size:.85rem;color:#94a3b8;margin:0 0 16px;line-height:1.45}
input[type=file]{width:100%;padding:12px;border:1px dashed #38bdf8;border-radius:12px;background:#162340;color:#e2e8f0;box-sizing:border-box;margin-bottom:14px}
button{width:100%;padding:12px;border:0;border-radius:12px;background:linear-gradient(135deg,#0284c7,#06b6d4);color:#fff;font-weight:700;font-size:.95rem;cursor:pointer}
button:disabled{opacity:.5;cursor:wait}
.bar{height:10px;background:#1e293b;border-radius:99px;overflow:hidden;margin-top:14px;display:none}
.fill{height:100%;width:0%;background:#38bdf8;transition:width .15s}
#msg{margin-top:12px;font-size:.85rem;color:#94a3b8;text-align:center}
a{display:block;text-align:center;margin-top:16px;color:#38bdf8;text-decoration:none;font-size:.85rem}
</style>
</head>
<body>
<div class="card">
  <h1>OTA Firmware Update (Wi-Fi)</h1>
  <p>Select a <b>firmware.bin</b> file (from <code>.pio/build/esp32dev/firmware.bin</code>) to flash new firmware without a USB cable.</p>
  <input type="file" id="file" accept=".bin">
  <button id="btn">Upload firmware</button>
  <div class="bar" id="bar"><div class="fill" id="fill"></div></div>
  <div id="msg"></div>
  <a href="/">← Back to Humidifier dashboard</a>
</div>
<script>
const btn = document.getElementById('btn');
const fileEl = document.getElementById('file');
const bar = document.getElementById('bar');
const fill = document.getElementById('fill');
const msg = document.getElementById('msg');

btn.onclick = () => {
  const f = fileEl.files[0];
  if (!f) { msg.textContent = 'Select a .bin file first'; return; }
  btn.disabled = true;
  bar.style.display = 'block';
  fill.style.width = '0%';
  msg.textContent = 'Uploading... do not disconnect power.';

  const fd = new FormData();
  fd.append('update', f, f.name);
  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/update', true);
  xhr.upload.onprogress = e => {
    if (e.lengthComputable) {
      const p = Math.round((e.loaded / e.total) * 100);
      fill.style.width = p + '%';
      msg.textContent = 'Uploading: ' + p + '%';
    }
  };
  xhr.onload = () => {
    if (xhr.status === 200) {
      fill.style.width = '100%';
      msg.style.color = '#34d399';
      msg.textContent = 'Success! ESP32 is rebooting...';
      setTimeout(() => location.href = '/', 5000);
    } else {
      msg.style.color = '#f87171';
      msg.textContent = 'Update failed: ' + xhr.responseText;
      btn.disabled = false;
    }
  };
  xhr.onerror = () => {
    msg.style.color = '#f87171';
    msg.textContent = 'Connection error during upload.';
    btn.disabled = false;
  };
  xhr.send(fd);
};
</script>
</body>
</html>
)rawliteral";
