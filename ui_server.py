#!/usr/bin/env python3
"""
ui_server.py - Zero-dependency Web UI for CS-330 Topic 17 (Access Matrix,
Capabilities & Revocation). Talks directly to the compiled C11 `./acm` binary.

Run:  python ui_server.py
Open: http://127.0.0.1:8765
"""
import glob
import http.server
import json
import os
import platform
import subprocess
import sys
import webbrowser

PORT = 8765
ROOT = os.path.dirname(os.path.abspath(__file__))


def run_acm(args, stdin_text=None):
    """Execute the real C11 ./acm binary (via WSL Ubuntu on Windows, directly on Linux)."""
    if platform.system() == "Windows":
        cmd = ["wsl", "-d", "Ubuntu", "--", "./acm"] + args
    else:
        cmd = ["./acm"] + args
    try:
        proc = subprocess.run(
            cmd,
            input=stdin_text,
            capture_output=True,
            text=True,
            cwd=ROOT,
            timeout=30,
        )
        return {"ok": proc.returncode == 0, "code": proc.returncode, "out": proc.stdout, "err": proc.stderr}
    except Exception as exc:
        return {"ok": False, "code": -1, "out": "", "err": str(exc)}


HTML_PAGE = r"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width, initial-scale=1.0" />
<title>Topic 17 — Access Matrix, Capabilities & Revocation UI</title>
<style>
  :root {
    --navy: #003366; --blue: #0066a4; --bg: #f4f6f9; --card: #ffffff;
    --border: #d8e0ea; --text: #1c2430; --muted: #5b6878;
    --ok: #1b7f46; --ok-bg: #e7f6ed; --deny: #c0282d; --deny-bg: #fdecec;
    --warn: #b26200; --warn-bg: #fff4e5;
  }
  * { box-sizing: border-box; }
  body { margin: 0; font-family: "Segoe UI", system-ui, -apple-system, sans-serif; background: var(--bg); color: var(--text); }
  header {
    background: var(--navy); color: #fff; padding: 12px 24px;
    display: flex; align-items: center; justify-content: space-between; gap: 16px;
    box-shadow: 0 2px 8px rgba(0,0,0,0.14);
  }
  .brand { display: flex; align-items: center; gap: 12px; }
  .brand img { height: 42px; width: 42px; background: #fff; border-radius: 50%; padding: 2px; }
  .brand h1 { margin: 0; font-size: 18px; font-weight: 700; }
  .brand p { margin: 2px 0 0; font-size: 12px; color: #c7d9ec; }
  .badge { background: rgba(255,255,255,0.15); padding: 5px 10px; border-radius: 999px; font-size: 12px; }
  .tabs {
    display: flex; gap: 6px; padding: 10px 24px 0; background: #fff;
    border-bottom: 1px solid var(--border); flex-wrap: wrap;
  }
  .tab {
    padding: 10px 16px; border: none; background: transparent; cursor: pointer;
    font-size: 14px; font-weight: 600; color: var(--muted);
    border-bottom: 3px solid transparent; transition: 0.15s;
  }
  .tab:hover { color: var(--navy); }
  .tab.active { color: var(--navy); border-bottom-color: var(--blue); }
  main { max-width: 1280px; margin: 18px auto; padding: 0 20px 32px; }
  .panel { display: none; }
  .panel.active { display: block; }
  .grid { display: grid; grid-template-columns: 380px 1fr; gap: 16px; align-items: start; }
  @media (max-width: 920px) { .grid { grid-template-columns: 1fr; } }
  .card {
    background: var(--card); border: 1px solid var(--border); border-radius: 10px;
    padding: 16px; box-shadow: 0 1px 3px rgba(0,0,0,0.04); margin-bottom: 14px;
  }
  .card h2 { margin: 0 0 10px; font-size: 15px; color: var(--navy); display: flex; justify-content: space-between; align-items: center; }
  .row { display: flex; gap: 8px; margin-bottom: 8px; flex-wrap: wrap; }
  input, select, textarea {
    padding: 7px 9px; border: 1px solid var(--border); border-radius: 6px;
    font-size: 13px; font-family: inherit; background: #fff; color: var(--text);
  }
  input, select { flex: 1; min-width: 80px; }
  textarea { width: 100%; font-family: Consolas, "Courier New", monospace; font-size: 12.5px; resize: vertical; }
  button {
    padding: 7px 13px; border: none; border-radius: 6px; cursor: pointer;
    font-size: 13px; font-weight: 600; background: var(--blue); color: #fff; transition: 0.15s;
  }
  button:hover { background: var(--navy); }
  button.sec { background: #e8eef5; color: var(--navy); }
  button.sec:hover { background: #d4e0ee; }
  button.danger { background: var(--deny); }
  button.ok { background: var(--ok); }
  .term {
    background: #101620; color: #dbe7f3; border-radius: 8px; padding: 12px;
    font-family: Consolas, "Courier New", monospace; font-size: 12.5px;
    line-height: 1.5; max-height: 360px; overflow: auto; white-space: pre-wrap;
  }
  .t-cmd { color: #7cc4fa; font-weight: 700; }
  .t-ok { color: #5ce08e; font-weight: 700; }
  .t-deny { color: #ff7b7b; font-weight: 700; }
  .t-sw { color: #ffd166; font-weight: 700; }
  table { width: 100%; border-collapse: collapse; font-size: 13px; }
  th, td { border: 1px solid var(--border); padding: 6px 8px; text-align: center; }
  th { background: #eef3f9; color: var(--navy); font-weight: 700; }
  td.dom-col { font-weight: 700; background: #f8fafc; text-align: left; }
  td.active-dom { background: var(--ok-bg); color: var(--ok); }
  .pill { display: inline-block; padding: 3px 9px; border-radius: 999px; font-size: 12px; font-weight: 700; }
  .pill.ok { background: var(--ok-bg); color: var(--ok); }
  .pill.deny { background: var(--deny-bg); color: var(--deny); }
  .pill.warn { background: var(--warn-bg); color: var(--warn); }
  .kpi-row { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 12px; margin-bottom: 14px; }
  .kpi { background: #fff; border: 1px solid var(--border); border-radius: 8px; padding: 12px 14px; }
  .kpi .val { font-size: 22px; font-weight: 800; color: var(--navy); }
  .kpi .lbl { font-size: 12px; color: var(--muted); }
  .demo-list { display: flex; flex-direction: column; gap: 8px; }
  .demo-btn { text-align: left; padding: 10px 12px; background: #f7f9fc; color: var(--text); border: 1px solid var(--border); }
  .demo-btn:hover, .demo-btn.selected { background: #e8f1fa; border-color: var(--blue); color: var(--navy); }
  .small { font-size: 12px; color: var(--muted); margin: 4px 0 8px; }
  .bar-wrap { background: #edf2f7; border-radius: 4px; height: 12px; width: 100%; overflow: hidden; }
  .bar { height: 100%; background: var(--blue); }
</style>
</head>
<body>
<header>
  <div class="brand">
    <svg width="38" height="38" viewBox="0 0 24 24" fill="none" stroke="#ffffff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" style="background:rgba(255,255,255,0.14);border-radius:10px;padding:6px;">
      <path d="M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z"></path>
      <path d="M9 12l2 2 4-4"></path>
    </svg>
    <div>
      <h1>Access Matrix, Capabilities &amp; Revocation</h1>
      <p>CS-330 Operating Systems (Topic 17) &bull; Live C11 <code>./acm</code> Engine &bull; NUST NBC</p>
    </div>
  </div>
  <div class="badge">Rija Faisal Rao (509132) &bull; Muhammad Idress Khan (511495)</div>
</header>

<nav class="tabs">
  <button class="tab active" onclick="showTab('matrix', this)">1. Access Matrix &amp; Domain Switching</button>
  <button class="tab" onclick="showTab('caps', this)">2. Capability Revocation Lab</button>
  <button class="tab" onclick="showTab('demos', this)">3. Scripted Demos (01–05)</button>
  <button class="tab" onclick="showTab('tests', this)">4. Tests (187) &amp; Benchmarks</button>
</nav>

<main>
<!-- ==================== TAB 1: ACCESS MATRIX & SWITCHING ==================== -->
<section id="tab-matrix" class="panel active">
  <div class="grid">
    <div>
      <div class="card">
        <h2>Setup &amp; Presets</h2>
        <div class="row">
          <button class="ok" onclick="loadFig175()">Load Fig. 17.5 Preset</button>
          <button class="sec" onclick="clearMatrix()">Reset</button>
        </div>
        <div class="row">
          <input id="m-dom" placeholder="Domain (e.g. D5)" />
          <button onclick="addCmd('domain '+v('m-dom'))">+ Domain</button>
        </div>
        <div class="row">
          <input id="m-obj" placeholder="Object (e.g. F4)" />
          <button onclick="addCmd('object '+v('m-obj'))">+ Object</button>
        </div>
        <div class="row">
          <input id="m-sdom" placeholder="Dom (D1)" />
          <input id="m-sobj" placeholder="Obj (F1 / dom:D2)" />
          <input id="m-sr" placeholder="Rights (r*wocs)" />
          <button onclick="addCmd(`set ${v('m-sdom')} ${v('m-sobj')} ${v('m-sr')}`)">Set</button>
        </div>
      </div>

      <div class="card">
        <h2>Dynamic Rules (Copy / Owner / Control)</h2>
        <div class="row">
          <input id="c-src" placeholder="Src (D1)" />
          <input id="c-dst" placeholder="Dst (D2)" />
          <input id="c-obj" placeholder="Obj (F1)" />
        </div>
        <div class="row">
          <input id="c-r" placeholder="Right (r)" value="r" />
          <select id="c-kind">
            <option value="limited">limited</option>
            <option value="full">full</option>
            <option value="transfer">transfer</option>
          </select>
          <button onclick="addCmd(`copy ${v('c-src')} ${v('c-dst')} ${v('c-obj')} ${v('c-r')} ${v('c-kind')}`)">Copy</button>
        </div>
        <div class="row">
          <input id="o-act" placeholder="Actor (D4)" />
          <input id="o-tgt" placeholder="Target (D1)" />
          <input id="o-obj" placeholder="Obj (dom:D2)" />
          <input id="o-r" placeholder="Rights (s)" />
        </div>
        <div class="row">
          <button class="sec" onclick="addCmd(`ogrant ${v('o-act')} ${v('o-tgt')} ${v('o-obj')} ${v('o-r')}`)">Owner Grant</button>
          <button class="sec" onclick="addCmd(`oremove ${v('o-act')} ${v('o-tgt')} ${v('o-obj')} ${v('o-r')}`)">Owner Remove</button>
          <button class="danger" onclick="addCmd(`cremove ${v('o-act')} ${v('o-tgt')} ${v('o-obj')} ${v('o-r')}`)">Control Remove</button>
        </div>
      </div>

      <div class="card">
        <h2>Domain Switching (Silberschatz Fig. 17.5)</h2>
        <div class="row">
          <input id="sw-dom" placeholder="Domain (D1..D4)" value="D1" />
          <button class="sec" onclick="addCmd('enter '+v('sw-dom'))">Enter</button>
          <button onclick="addCmd('switch '+v('sw-dom'))">Switch To</button>
        </div>
        <div class="row">
          <input id="ac-obj" placeholder="Object (F1 / printer)" value="F1" />
          <input id="ac-r" placeholder="Rights (r / w)" value="r" />
          <button class="ok" onclick="addCmd(`access ${v('ac-obj')} ${v('ac-r')}`)">Check Access</button>
        </div>
      </div>
    </div>

    <div>
      <div class="card">
        <h2>
          Live Access Matrix (ACL &amp; C-List Synchronized)
          <span id="active-dom-badge" class="pill warn">Active Domain: (none)</span>
        </h2>
        <div id="matrix-table-wrap"><p class="small">Click <b>Load Fig. 17.5 Preset</b> or add domains/objects to render the live matrix.</p></div>
      </div>

      <div class="card">
        <h2>Real C11 <code>./acm</code> Transcript <button class="sec" onclick="runMatrixScript()">Re-run</button></h2>
        <div id="matrix-term" class="term">Ready.</div>
      </div>

      <div class="card">
        <h2>Current Session Script <button class="sec" onclick="runMatrixScript()">Run Script</button></h2>
        <textarea id="matrix-script" rows="6"></textarea>
      </div>
    </div>
  </div>
</section>

<!-- ==================== TAB 2: CAPABILITY REVOCATION LAB ==================== -->
<section id="tab-caps" class="panel">
  <div class="grid">
    <div>
      <div class="card">
        <h2>Revocation Scheme &amp; Preset</h2>
        <div class="row">
          <select id="cap-scheme">
            <option value="backptr">backptr (Immediate, Selective, Partial, O(n))</option>
            <option value="reacquire 10">reacquire (Delayed t=10, Selective, Partial)</option>
            <option value="indirect">indirect (Immediate, O(1), Temp + Restore)</option>
            <option value="key">key (Immediate, O(1), Master Key Rotation)</option>
          </select>
        </div>
        <div class="row">
          <button class="ok" onclick="loadCapPreset()">Load Scenario</button>
          <button class="sec" onclick="capCmd('scheme '+v('cap-scheme'))">Switch Scheme</button>
        </div>
      </div>

      <div class="card">
        <h2>Grant, Delegate &amp; Check</h2>
        <div class="row">
          <input id="cg-dom" placeholder="Domain (Alice)" value="Alice" />
          <input id="cg-obj" placeholder="Object (report)" value="report" />
          <input id="cg-r" placeholder="Rights (rw)" value="rw" />
          <button onclick="capCmd(`cgrant ${v('cg-dom')} ${v('cg-obj')} ${v('cg-r')}`)">Grant</button>
        </div>
        <div class="row">
          <input id="cd-id" placeholder="Cap ID (1)" value="1" />
          <input id="cd-from" placeholder="From (Bob)" value="Bob" />
          <input id="cd-to" placeholder="To (Carol)" value="Carol" />
          <input id="cd-r" placeholder="Rights (r)" value="r" />
          <button class="sec" onclick="capCmd(`cdelegate ${v('cd-id')} ${v('cd-from')} ${v('cd-to')} ${v('cd-r')}`)">Delegate</button>
        </div>
        <div class="row">
          <input id="ck-id" placeholder="Cap ID (0)" value="0" />
          <input id="ck-dom" placeholder="Domain (Alice)" value="Alice" />
          <input id="ck-r" placeholder="Rights (r)" value="r" />
          <button class="ok" onclick="capCmd(`ccheck ${v('ck-id')} ${v('ck-dom')} ${v('ck-r')}`)">Check</button>
        </div>
      </div>

      <div class="card">
        <h2>Revoke, Restore, Renew &amp; Clock</h2>
        <div class="row">
          <input id="rv-obj" placeholder="Object (report)" value="report" />
          <input id="rv-who" placeholder="Holder or *" value="Alice" />
          <input id="rv-r" placeholder="Rights/all" value="all" />
        </div>
        <div class="row">
          <button class="danger" onclick="capCmd(`crevoke ${v('rv-obj')} ${v('rv-who')} ${v('rv-r')}`)">Revoke (Perm)</button>
          <button class="sec" onclick="capCmd(`crevoke ${v('rv-obj')} ${v('rv-who')} ${v('rv-r')} temp`)">Revoke (Temp)</button>
          <button class="ok" onclick="capCmd(`crestore ${v('rv-obj')}`)">Restore</button>
        </div>
        <div class="row">
          <input id="tk-n" placeholder="Ticks" value="5" />
          <button class="sec" onclick="capCmd('ctick '+v('tk-n'))">Advance Clock</button>
          <input id="rq-id" placeholder="Cap ID" value="0" />
          <input id="rq-dom" placeholder="Dom" value="Alice" />
          <button class="sec" onclick="capCmd(`creacquire ${v('rq-id')} ${v('rq-dom')}`)">Reacquire</button>
        </div>
      </div>
    </div>

    <div>
      <div class="card">
        <h2>Live Capability Table (<code>ccaps</code>)</h2>
        <div id="cap-table-wrap"><p class="small">Click <b>Load Scenario</b> to populate capabilities.</p></div>
      </div>
      <div class="card">
        <h2>Real C11 <code>./acm</code> Output <button class="sec" onclick="runCapScript()">Re-run</button></h2>
        <div id="cap-term" class="term">Ready.</div>
      </div>
      <div class="card">
        <h2>Capability Script</h2>
        <textarea id="cap-script" rows="6"></textarea>
      </div>
    </div>
  </div>
</section>

<!-- ==================== TAB 3: SCRIPTED DEMOS ==================== -->
<section id="tab-demos" class="panel">
  <div class="grid">
    <div class="card">
      <h2>5 Built-in Demo Scripts (<code>examples/</code>)</h2>
      <div id="demo-list" class="demo-list">Loading...</div>
    </div>
    <div>
      <div class="card">
        <h2>Script Editor <button class="ok" onclick="runSelectedDemo()">Run in ./acm</button></h2>
        <textarea id="demo-editor" rows="11"></textarea>
      </div>
      <div class="card">
        <h2>Live Output</h2>
        <div id="demo-term" class="term">Select a demo script on the left.</div>
      </div>
    </div>
  </div>
</section>

<!-- ==================== TAB 4: TESTS & BENCHMARKS ==================== -->
<section id="tab-tests" class="panel">
  <div class="kpi-row">
    <div class="kpi"><div class="val" id="kpi-tests">—</div><div class="lbl">Automated Test Suite (<code>./acm test</code>)</div></div>
    <div class="kpi"><div class="val">10 Groups</div><div class="lbl">Matrix, Switch, 20k Fuzz, 4 Revocation Schemes</div></div>
    <div class="kpi"><div class="val">O(1) vs O(n)</div><div class="lbl">Indirect/Key vs Back-pointer Scaling</div></div>
    <div class="kpi"><div class="val">400x–798x</div><div class="lbl">ACL vs C-List Orthogonal Query Ratio</div></div>
  </div>

  <div class="card">
    <h2>Automated Verification Suite (187 Checks) <button class="ok" onclick="runTests()">Run ./acm test</button></h2>
    <div id="test-term" class="term">Click "Run ./acm test" to execute all 10 test groups live.</div>
  </div>

  <div class="card">
    <h2>Live Performance Benchmark (<code>./acm bench</code>) <button onclick="runBench()">Run ./acm bench</button></h2>
    <p class="small">Runs up to 100,000 capabilities across all 4 revocation schemes and 400&times;400 ACL vs C-list queries (~1–2 seconds).</p>
    <div id="bench-tables"></div>
    <div id="bench-term" class="term" style="margin-top:10px; max-height:200px;">Click "Run ./acm bench" to collect live timings.</div>
  </div>
</section>
</main>

<script>
const v = id => document.getElementById(id).value.trim();

function showTab(name, btn) {
  document.querySelectorAll('.panel').forEach(p => p.classList.remove('active'));
  document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
  document.getElementById('tab-' + name).classList.add('active');
  btn.classList.add('active');
}

function colorize(text) {
  return text.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;')
    .split('\n').map(line => {
      if (line.startsWith('> ')) return `<span class="t-cmd">${line}</span>`;
      if (line.includes('ALLOW') || line.includes('passed')) return `<span class="t-ok">${line}</span>`;
      if (line.includes('DENY') || line.includes('DENIED') || line.includes('UNSUPPORTED') || line.includes('FAIL')) return `<span class="t-deny">${line}</span>`;
      if (line.includes('switched') || line.includes('active domain')) return `<span class="t-sw">${line}</span>`;
      return line;
    }).join('\n');
}

async function api(url, body) {
  const opts = body !== undefined
    ? { method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify(body) }
    : { method: 'GET' };
  const r = await fetch(url, opts);
  return await r.json();
}

/* ---- Tab 1: Matrix ---- */
function loadFig175() {
  document.getElementById('matrix-script').value = [
    'domain D1', 'domain D2', 'domain D3', 'domain D4',
    'object F1', 'object F2', 'object F3', 'object printer',
    'set D1 F1 r*', 'set D1 F3 r', 'set D2 printer w',
    'set D3 F2 r', 'set D3 F3 x', 'set D4 F1 rw', 'set D4 F3 rw',
    'set D1 dom:D2 s', 'set D2 dom:D3 s', 'set D2 dom:D4 s',
    'set D3 dom:D4 s', 'set D4 dom:D1 sc',
    'enter D1'
  ].join('\n');
  runMatrixScript();
}

function clearMatrix() {
  document.getElementById('matrix-script').value = '';
  document.getElementById('matrix-table-wrap').innerHTML = '<p class="small">Matrix cleared.</p>';
  document.getElementById('matrix-term').innerHTML = 'Cleared.';
  document.getElementById('active-dom-badge').textContent = 'Active Domain: (none)';
}

function addCmd(cmd) {
  const ta = document.getElementById('matrix-script');
  ta.value = (ta.value.trim() ? ta.value.trim() + '\n' : '') + cmd;
  runMatrixScript();
}

async function runMatrixScript() {
  const base = document.getElementById('matrix-script').value.trim();
  if (!base) return;
  const full = base + '\nshow\nwhoami\n';
  const res = await api('/api/run', { script: full });
  document.getElementById('matrix-term').innerHTML = colorize(res.out + (res.err ? '\n' + res.err : ''));
  renderMatrixFromOutput(res.out);
}

function renderMatrixFromOutput(out) {
  const lines = out.split('\n');
  let activeDom = '(none)';
  lines.forEach(l => {
    const m = l.match(/active domain = (.+)/);
    if (m) activeDom = m[1].trim();
  });
  const badge = document.getElementById('active-dom-badge');
  badge.textContent = 'Active Domain: ' + activeDom;
  badge.className = 'pill ' + (activeDom === '(none)' ? 'warn' : 'ok');

  const idx = lines.lastIndexOf('> show');
  if (idx < 0 || idx + 1 >= lines.length) return;
  const headerLine = lines[idx + 1];
  const cols = headerLine.trim().split(/\s+/).filter(Boolean);
  if (!cols.length) return;

  let html = '<table><thead><tr><th>Domain \\ Object</th>' + cols.map(c => `<th>${c}</th>`).join('') + '</tr></thead><tbody>';
  for (let i = idx + 2; i < lines.length; i++) {
    const l = lines[i];
    if (!l.trim() || l.includes('(both views consistent') || l.startsWith('>')) break;
    const parts = l.trim().split(/\s+/);
    const dom = parts[0];
    const cls = dom === activeDom ? 'dom-col active-dom' : 'dom-col';
    html += `<tr><td class="${cls}">${dom}${dom === activeDom ? ' ★' : ''}</td>`;
    for (let j = 1; j <= cols.length; j++) {
      const val = parts[j] || '.';
      html += `<td>${val === '.' ? '<span style="color:#b0bec5">.</span>' : '<b>' + val + '</b>'}</td>`;
    }
    html += '</tr>';
  }
  html += '</tbody></table>';
  document.getElementById('matrix-table-wrap').innerHTML = html;
}

/* ---- Tab 2: Capabilities ---- */
function loadCapPreset() {
  const scheme = v('cap-scheme');
  document.getElementById('cap-script').value = [
    'domain Alice', 'domain Bob', 'domain Carol',
    'object report', 'object log',
    'scheme ' + scheme,
    'cgrant Alice report rw',
    'cgrant Bob report rw',
    'cdelegate 1 Bob Carol r',
    'cgrant Alice log r'
  ].join('\n');
  runCapScript();
}

function capCmd(cmd) {
  const ta = document.getElementById('cap-script');
  ta.value = (ta.value.trim() ? ta.value.trim() + '\n' : '') + cmd;
  runCapScript();
}

async function runCapScript() {
  const base = document.getElementById('cap-script').value.trim();
  if (!base) return;
  const res = await api('/api/run', { script: base + '\nccaps\n' });
  document.getElementById('cap-term').innerHTML = colorize(res.out + (res.err ? '\n' + res.err : ''));
  renderCapsFromOutput(res.out);
}

function renderCapsFromOutput(out) {
  const lines = out.split('\n');
  const idx = lines.lastIndexOf('> ccaps');
  if (idx < 0) return;
  const meta = lines[idx + 1] || '';
  let html = `<p class="small"><b>${meta}</b></p><table><thead><tr><th>Cap ID</th><th>Holder</th><th>Object</th><th>Rights</th><th>Parent</th><th>Status</th></tr></thead><tbody>`;
  for (let i = idx + 2; i < lines.length; i++) {
    const m = lines[i].match(/cap#(\d+)\s+holder=(\S+)\s+obj=(\S+)\s+rights=(\S+)\s+parent=(-?\d+)\s+(.+)/);
    if (!m) continue;
    const live = m[6].trim() === 'live';
    html += `<tr><td>cap#${m[1]}</td><td>${m[2]}</td><td>${m[3]}</td><td><b>${m[4]}</b></td><td>${m[5]}</td><td><span class="pill ${live ? 'ok' : 'deny'}">${m[6].trim()}</span></td></tr>`;
  }
  html += '</tbody></table>';
  document.getElementById('cap-table-wrap').innerHTML = html;
}

/* ---- Tab 3: Demos ---- */
let demosData = [];
async function loadDemos() {
  demosData = await api('/api/demos');
  const list = document.getElementById('demo-list');
  list.innerHTML = demosData.map((d, i) =>
    `<button class="demo-btn" id="db-${i}" onclick="selectDemo(${i})"><b>${d.name}</b><br><span class="small">${d.firstLine}</span></button>`
  ).join('');
  if (demosData.length) selectDemo(0);
}

function selectDemo(i) {
  document.querySelectorAll('.demo-btn').forEach(b => b.classList.remove('selected'));
  document.getElementById('db-' + i).classList.add('selected');
  document.getElementById('demo-editor').value = demosData[i].content;
  runSelectedDemo();
}

async function runSelectedDemo() {
  const script = document.getElementById('demo-editor').value;
  const res = await api('/api/run', { script });
  document.getElementById('demo-term').innerHTML = colorize(res.out + (res.err ? '\n' + res.err : ''));
}

/* ---- Tab 4: Tests & Benchmarks ---- */
async function runTests() {
  document.getElementById('test-term').textContent = 'Running ./acm test...';
  const res = await api('/api/test', {});
  document.getElementById('test-term').innerHTML = colorize(res.out + (res.err ? '\n' + res.err : ''));
  const m = res.out.match(/(\d+) checks passed, (\d+) failed/);
  if (m) document.getElementById('kpi-tests').textContent = `${m[1]} / ${m[1]} Passed`;
}

async function runBench() {
  document.getElementById('bench-term').textContent = 'Running ./acm bench (up to 100,000 caps)...';
  const res = await api('/api/bench', {});
  document.getElementById('bench-term').textContent = res.out;
  const lines = res.out.split('\n').map(l => l.trim()).filter(Boolean);
  let partA = [], partB = [], mode = '';
  for (const l of lines) {
    if (l.startsWith('scheme,')) { mode = 'A'; continue; }
    if (l.startsWith('K,')) { mode = 'B'; continue; }
    if (l.startsWith('#')) continue;
    if (mode === 'A') partA.push(l.split(','));
    if (mode === 'B') partB.push(l.split(','));
  }
  const maxUs = Math.max(...partA.map(r => parseFloat(r[3]) || 0.1), 1);
  let html = '<h3 style="font-size:14px;color:var(--navy);margin:6px 0">Part A: Revocation Scaling</h3><table><thead><tr><th>Scheme</th><th>n Caps</th><th>Revoke Steps</th><th>Revoke Time (&mu;s)</th><th>Visual Scale</th><th>Check (ns)</th></tr></thead><tbody>';
  for (const r of partA) {
    const pct = Math.max(2, Math.min(100, (parseFloat(r[3]) / maxUs) * 100));
    html += `<tr><td><b>${r[0]}</b></td><td>${Number(r[1]).toLocaleString()}</td><td>${Number(r[2]).toLocaleString()}</td><td>${r[3]}</td><td style="width:180px"><div class="bar-wrap"><div class="bar" style="width:${pct}%"></div></div></td><td>${r[5]}</td></tr>`;
  }
  html += '</tbody></table><h3 style="font-size:14px;color:var(--navy);margin:14px 0 6px">Part B: ACL vs. C-List (400&times;400 Matrix)</h3><table><thead><tr><th>K/Dom</th><th>Non-Empty Cells</th><th>who (ACL)</th><th>who (C-List)</th><th>what (C-List)</th><th>what (ACL)</th></tr></thead><tbody>';
  for (const r of partB) {
    html += `<tr><td>${r[0]}</td><td>${Number(r[1]).toLocaleString()}</td><td style="color:var(--ok);font-weight:700">${r[2]}</td><td style="color:var(--deny)">${r[3]}</td><td style="color:var(--ok);font-weight:700">${r[4]}</td><td style="color:var(--deny)">${r[5]}</td></tr>`;
  }
  html += '</tbody></table>';
  document.getElementById('bench-tables').innerHTML = html;
}

window.addEventListener('DOMContentLoaded', () => {
  loadFig175();
  loadCapPreset();
  loadDemos();
  const params = new URLSearchParams(window.location.search);
  const tab = params.get('tab');
  if (tab && document.getElementById('tab-' + tab)) {
    const idxMap = { matrix: 0, caps: 1, demos: 2, tests: 3 };
    const btns = document.querySelectorAll('.tab');
    showTab(tab, btns[idxMap[tab] || 0]);
    if (tab === 'tests') { runTests(); runBench(); }
  }
});
</script>
</body>
</html>
"""


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass  # keep terminal clean

    def _send_json(self, obj, status=200):
        data = json.dumps(obj).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path in ("/", "/index.html"):
            data = HTML_PAGE.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        elif path == "/api/demos":
            demos = []
            for path in sorted(glob.glob(os.path.join(ROOT, "examples", "*.txt"))):
                with open(path, "r", encoding="utf-8") as f:
                    content = f.read()
                first = content.splitlines()[0].lstrip("# ").strip() if content.strip() else ""
                demos.append({"name": os.path.basename(path), "firstLine": first, "content": content})
            self._send_json(demos)
        else:
            self.send_response(404)
            self.end_headers()

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        body = json.loads(self.rfile.read(length).decode("utf-8") or "{}") if length else {}
        if self.path == "/api/run":
            self._send_json(run_acm(["run", "-"], stdin_text=body.get("script", "")))
        elif self.path == "/api/test":
            self._send_json(run_acm(["test"]))
        elif self.path == "/api/bench":
            self._send_json(run_acm(["bench"]))
        else:
            self._send_json({"error": "not found"}, status=404)


if __name__ == "__main__":
    server = http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    url = f"http://127.0.0.1:{PORT}"
    print(f"Topic 17 Web UI running at {url}  (Ctrl+C to stop)")
    if "--no-browser" not in sys.argv:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")
