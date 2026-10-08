import "./style.css";
import { on, send, fn } from "./bridge.js";
import { clamp, clone, esc, noteName, isBlack, sgn, thumb, DGRID, fmtDur, sameDur } from "./util.js";

// UI shell (ticket 22): top bar, piano strip, pitch meter, popovers. Block editor (ticket 23) replaces renderEd().
const $ = (id) => document.getElementById(id);
const S = {
  p: {}, info: {}, layout: { globalDuration: { num: 1, den: 8 }, shapes: [], bindings: [] }, library: { layouts: [], factoryShapes: [] },
  learn: -1, canUndo: false, canRedo: false, sel: null, held: new Set(), dragging: null, pop: null, settings: {},
};
const LO = 36, HI = 83; // piano: C2..B5
const binding = (n) => S.layout.bindings.find((b) => b.note === n);
const shapeOf = (id) => S.layout.shapes.find((s) => s.id === id);

// ---------- params ----------
const KN = {
  basePitch: { l: "Pitch", step: 1, bi: 1, f: (v) => sgn(v) + " st" },
  fine: { l: "Fine", step: 1, fineStep: 0.1, bi: 1, f: (v) => sgn(v, v % 1 ? 1 : 0) + " ¢" },
  mix: { l: "Mix", step: 0.01, fineStep: 0.001, f: (v) => Math.round(v * 100) + " %" },
};
const TG = { formant: ["Formant", "Off", "On"], mixLaw: ["Mix law", "Linear", "Eq-pwr"], dryAlign: ["Dry align", "Off", "On"], quality: ["Quality", "Normal", "High"] };
const SEL = ["engine", "midiChannel"];

function setParam(id, value, gesture = true) {
  S.p[id] = value;
  if (gesture) send("param.gesture", { id, begin: true });
  send("param.set", { id, value });
  if (gesture) send("param.gesture", { id, begin: false });
  showParam(id);
}

function showParam(id) {
  if (KN[id]) $("k-" + id).innerHTML = knobInner(id);
  else if (TG[id]) $("t-" + id).classList.toggle("on", S.p[id] > 0.5);
  else if (SEL.includes(id)) $(id).value = S.p[id];
}

const P = (a, r) => [30 + r * Math.sin((a * Math.PI) / 180), 30 - r * Math.cos((a * Math.PI) / 180)];
const arc = (a0, a1, r) => {
  if (a1 - a0 < 0.5) return "";
  const [x0, y0] = P(a0, r), [x1, y1] = P(a1, r);
  return `M${x0} ${y0}A${r} ${r} 0 ${a1 - a0 > 180 ? 1 : 0} 1 ${x1} ${y1}`;
};
function knobInner(id) {
  const d = KN[id], { min, max } = S.info[id], v = S.p[id], a = -135 + (270 * (v - min)) / (max - min), a0 = d.bi ? 0 : -135;
  let ticks = "";
  for (let i = 0; i <= 10; i++) {
    const t = -135 + 27 * i, [x0, y0] = P(t, 27.5), [x1, y1] = P(t, i % 5 ? 29.5 : 31);
    ticks += `<line class="k-tick" x1="${x0}" y1="${y0}" x2="${x1}" y2="${y1}"/>`;
  }
  const [px0, py0] = P(a, 5), [px1, py1] = P(a, 15);
  return `<svg viewBox="0 0 60 60">${ticks}<path class="k-track" d="${arc(-135, 135, 24)}"/><path class="k-arc" d="${arc(Math.min(a0, a), Math.max(a0, a), 24)}"/>`
    + `<circle class="k-skirt" cx="30" cy="30" r="19.5"/><circle class="k-cap" cx="30" cy="30" r="15"/><line class="k-ptr" x1="${px0}" y1="${py0}" x2="${px1}" y2="${py1}"/></svg>`
    + `<div class="k-val">${d.f(v)}</div><div class="k-lbl">${d.l}</div>`;
}

function buildTopBar() {
  $("knobs").innerHTML = Object.keys(KN).map((id) => `<div class="knob" id="k-${id}" data-k="${id}" title="drag ↕ · Shift = fine · double-click = reset"></div>`).join("");
  $("tgs").innerHTML = Object.entries(TG).map(([id, [cap, off, onTxt]]) =>
    `<button class="tg" id="t-${id}" data-act="tg" data-id="${id}"><span class="tg-cap">${cap}</span>`
    + `<span class="tg-body"><span class="tg-led"></span><span class="tg-track"><span class="tg-thumb"></span></span></span>`
    + `<span class="tg-val"><i class="off">${off}</i><i class="on">${onTxt}</i></span></button>`).join("");
  for (const id of SEL) {
    const el = $(id);
    el.innerHTML = "";
    S.info[id].choices.forEach((c, i) => el.add(new Option(id === "midiChannel" && i ? "Ch " + c : c, i)));
  }
}

// Knob: vertical drag (200 px = full range, Shift = 4x finer + fine step), double-click = default; one gesture per drag.
$("knobs").addEventListener("pointerdown", (e) => {
  const el = e.target.closest(".knob");
  if (!el) return;
  const id = el.dataset.k, d = KN[id], { min, max } = S.info[id];
  let acc = S.p[id], y = e.clientY;
  S.dragging = id;
  el.setPointerCapture(e.pointerId);
  send("param.gesture", { id, begin: true });
  const move = (ev) => {
    acc = clamp(acc + ((y - ev.clientY) * (max - min)) / (ev.shiftKey ? 800 : 200), min, max);
    y = ev.clientY;
    const step = ev.shiftKey && d.fineStep ? d.fineStep : d.step;
    const v = +clamp(Math.round(acc / step) * step, min, max).toFixed(3);
    if (v !== S.p[id]) setParam(id, v, false);
  };
  const up = () => {
    el.removeEventListener("pointermove", move);
    el.removeEventListener("pointerup", up);
    el.removeEventListener("pointercancel", up);
    send("param.gesture", { id, begin: false });
    S.dragging = null;
  };
  el.addEventListener("pointermove", move);
  el.addEventListener("pointerup", up);
  el.addEventListener("pointercancel", up);
});
$("knobs").addEventListener("dblclick", (e) => {
  const el = e.target.closest(".knob");
  if (el) setParam(el.dataset.k, S.info[el.dataset.k].default);
});
for (const id of SEL) $(id).addEventListener("change", (e) => setParam(id, Number(e.target.value)));

// ---------- Layout ----------
function editLayout(reason, change) {
  const l = clone(S.layout);
  change(l);
  S.layout = l;
  send("layout.update", { reason, layout: l });
  renderLayout();
}
const uniqueId = (l, base) => {
  let id = base;
  for (let i = 2; l.shapes.some((s) => s.id === id); i++) id = base + "-" + i;
  return id;
};
const INSTANT = { id: "instant", name: "Instant", points: [[0, 1], [1, 1]], tension: [0] };
const addBlock = (note) => editLayout("add", (l) => {
  const f = S.library.factoryShapes.find((s) => s.id === "instant") || INSTANT;
  const id = uniqueId(l, f.id);
  l.shapes.push({ ...clone(f), id });
  l.bindings.push({ note, block: { shape: id, amount: 2 } }); // new Block defaults (ticket 13)
});

function renderBar() {
  $("gdur").textContent = fmtDur(S.layout.globalDuration) + " ▾";
  $("lname").textContent = S.layout.name ?? "";
  $("undo").disabled = !S.canUndo;
  $("redo").disabled = !S.canRedo;
}

function renderPiano() {
  const el = $("piano"), pw = el.clientWidth;
  let nW = 0;
  for (let n = LO; n <= HI; n++) if (!isBlack(n)) nW++;
  const ww = pw / nW, bw = ww * 0.62;
  let wi = 0, o = "";
  for (let n = LO; n <= HI; n++) {
    const b = binding(n), bl = isBlack(n), left = bl ? wi * ww - bw / 2 : wi * ww, w = bl ? bw : ww, sh = b && shapeOf(b.block.shape);
    if (!bl) wi++;
    const cls = ["key", bl ? "b" : "w", b && "bound", n === S.sel && "sel", S.held.has(n) && "held", S.learn === n && "learn"].filter(Boolean).join(" ");
    o += `<div class="${cls}" data-act="key" data-n="${n}" style="left:${left}px;width:${w}px" title="${noteName(n)}${sh ? " · " + esc(sh.name) : ""}">`
      + (sh ? thumb(sh, b.block.amount, Math.max(4, Math.floor(w - (bl ? 5 : 8))), bl ? 9 : 12) + `<span class="kamt">${sgn(b.block.amount)}</span>` : "")
      + (!bl && n % 12 === 0 ? `<span class="kname">${noteName(n)}</span>` : "") + "</div>";
  }
  el.innerHTML = o;
}
const lightKey = (n) => document.querySelector(`.key[data-n="${n}"]`)?.classList.toggle("held", S.held.has(n));

// ponytail: Block summary placeholder; ticket 23 puts the Block editor here.
function renderEd() {
  const n = S.sel, b = n != null && binding(n), sh = b && shapeOf(b.block.shape), ed = $("ed");
  if (n == null) return (ed.innerHTML = "Click a key to select it");
  if (!b) return (ed.innerHTML = `<div class="blk-note">${noteName(n)}<small>note ${n}</small></div><div>No Block on this key</div><button class="btn" data-act="add">Add Block</button>`);
  const armed = S.learn === n;
  ed.innerHTML = `<div class="row"><div class="blk-note">${noteName(n)}<small>note ${n}</small></div>`
    + `<button class="btn${armed ? " armed" : ""}" data-act="learn">${armed ? "Learning… play a note" : "Learn"}</button></div>`
    + (sh ? thumb(sh, b.block.amount, 200, 60) : "")
    + `<div class="row"><span>Shape <b>${esc(sh?.name ?? "?")}</b></span><span>Amount <b>${sgn(b.block.amount)} st</b></span>`
    + `<span>Duration <b>${b.block.duration ? fmtDur(b.block.duration) : "global (" + fmtDur(S.layout.globalDuration) + ")"}</b></span></div>`;
}

function renderStatus() {
  $("hint").innerHTML = S.learn >= 0
    ? `<b class="lrn">LEARN</b> armed on ${noteName(S.learn)} — play a MIDI note to bind it`
    : "Click a key to select · bound keys show Shape + Amount";
}

function renderLayout() {
  renderBar();
  renderPiano();
  renderEd();
  renderStatus();
  if (S.pop?.kind === "dur") renderPop();
}

// ---------- popovers: Global Duration, Layout menu, settings ----------
function renderPop() {
  const p = S.pop, el = $("pop");
  if (!p) return (el.innerHTML = "");
  let body = "";
  if (p.kind === "dur") {
    const cur = S.layout.globalDuration, cell = (lbl, d) => `<button class="btn${sameDur(d, cur) ? " on" : ""}" data-act="dset" data-d='${JSON.stringify(d)}'>${lbl}</button>`;
    if (p.tab === "note") {
      body = `<div class="dgrid"><span></span><span>straight</span><span>dotted</span><span>triplet</span>`;
      for (let i = 0; i < DGRID.length; i += 3) body += `<span>${DGRID[i][0]}</span>` + DGRID.slice(i, i + 3).map((g) => cell(g[0], { num: g[1], den: g[2] })).join("");
      body += "</div>";
    } else if (p.tab === "bars") body = `<div class="chips">${[1, 2, 3, 4].map((n) => cell(n + (n > 1 ? " bars" : " bar"), { bars: n })).join("")}</div>`;
    else {
      const ms = Math.round(cur.ms ?? 250);
      body = `<div class="fld"><input type="range" min="10" max="2000" step="10" value="${ms}" data-ms style="width:150px;accent-color:var(--acc)">`
        + `<input type="number" min="1" max="10000" value="${ms}" data-ms class="btn" style="width:64px;cursor:text"> ms</div>`;
    }
    body = `<div class="ptabs">${[["note", "Note"], ["bars", "Bars"], ["ms", "ms"]].map(([k, l]) => `<button class="btn${p.tab === k ? " on" : ""}" data-act="ptab" data-tab="${k}">${l}</button>`).join("")}`
      + `<span class="sp"></span><span class="lbl" style="align-self:center">Global Duration</span></div>` + body;
  } else if (p.kind === "menu") {
    const presets = S.library.layouts.map((n) => `<button class="btn" data-act="preset" data-name="${esc(n)}">${esc(n)}</button>`).join("") || `<button class="btn" disabled>(none saved)</button>`;
    body = `<span class="lbl">Presets</span>${presets}<hr><button class="btn" data-act="import">Import Layout…</button><button class="btn" data-act="export">Export Layout…</button>`
      + `<hr><button class="btn" disabled title="ticket 23">Chromatic generator…</button>`;
  } else {
    body = `<span class="lbl">Theme</span>` + Object.entries(THEMES).map(([k, l]) => `<button class="btn${S.settings.theme === k ? " on" : ""}" data-act="theme" data-t="${k}">${l}</button>`).join("");
  }
  el.innerHTML = `<div class="pop${p.kind === "dur" ? "" : " menu"}" style="left:${p.x}px;top:${p.y}px">${body}</div>`;
}
function openPop(kind, anchor) {
  if (S.pop?.kind === kind) return (S.pop = null);
  const r = anchor.getBoundingClientRect(), w = kind === "dur" ? 270 : 200;
  const d = S.layout.globalDuration;
  S.pop = { kind, tab: d.ms != null ? "ms" : d.bars ? "bars" : "note", x: clamp(r.left, 8, innerWidth - w - 8), y: r.bottom + 4 };
}
const setGlobalDuration = (d) => editLayout("globalDuration", (l) => (l.globalDuration = d));

// ---------- theme (per-user setting, native settings.json) ----------
const THEMES = { hardware: "Hardware", flat: "Flat", neon: "Neon" };
function applyTheme(t) {
  S.settings.theme = THEMES[t] ? t : "hardware";
  document.body.className = "theme-" + S.settings.theme;
}
applyTheme("hardware");
fn("getSettings")().then((s) => {
  if (s && typeof s === "object") S.settings = s;
  applyTheme(S.settings.theme);
});

// ---------- actions ----------
const toast = (m) => {
  const t = $("toast");
  t.textContent = m;
  t.hidden = false;
  clearTimeout(toast.t);
  toast.t = setTimeout(() => (t.hidden = true), 2000);
};
function act(a, el) {
  switch (a) {
    case "tg": return setParam(el.dataset.id, S.p[el.dataset.id] > 0.5 ? 0 : 1);
    case "undo": return send("layout.undo");
    case "redo": return send("layout.redo");
    case "dur": case "menu": case "gear": openPop(a, el); break;
    case "ptab": S.pop.tab = el.dataset.tab; break;
    case "dset": S.pop = null; setGlobalDuration(JSON.parse(el.dataset.d)); break;
    case "preset": S.pop = null; send("layout.loadPreset", { name: el.dataset.name }); break;
    case "import": S.pop = null; send("layout.import"); break;
    case "export": S.pop = null; send("layout.export", { name: S.layout.name }); break;
    case "theme": applyTheme(el.dataset.t); fn("setSettings")(S.settings); break;
    case "key": S.sel = +el.dataset.n; renderPiano(); renderEd(); return;
    case "add": return addBlock(S.sel);
    case "learn": // only bound keys can arm (native ignores unbound too)
      if (S.learn === S.sel) send("learn.cancel");
      else if (binding(S.sel)) send("learn.arm", { block: S.sel });
      return;
  }
  renderPop();
}
document.addEventListener("click", (e) => {
  const a = e.target.closest("[data-act]");
  if (S.pop && !e.target.closest(".pop") && !(a && ["dur", "menu", "gear"].includes(a.dataset.act))) {
    S.pop = null;
    renderPop();
  }
  if (a && !a.disabled) act(a.dataset.act, a);
});
document.addEventListener("change", (e) => {
  if ("ms" in e.target.dataset) setGlobalDuration({ ms: clamp(Math.round(+e.target.value) || 10, 1, 10000) });
});
document.addEventListener("input", (e) => {
  if ("ms" in e.target.dataset) for (const i of document.querySelectorAll("[data-ms]")) if (i !== e.target) i.value = e.target.value;
});
addEventListener("resize", renderPiano);

// ---------- native -> UI ----------
on["state.full"] = (m) => {
  Object.assign(S, { p: m.params, info: m.paramInfo, layout: m.layout, library: m.library, learn: m.learn, canUndo: m.canUndo, canRedo: m.canRedo });
  S.held.clear(); // stale feed was dropped natively
  buildTopBar();
  Object.keys(S.p).forEach(showParam);
  renderLayout();
};
on["param.changed"] = ({ id, value }) => {
  if (id === S.dragging || !(id in S.p)) return; // own drag echoes lag behind the pointer
  S.p[id] = value;
  showParam(id);
};
on["layout.changed"] = (m) => {
  Object.assign(S, { layout: m.layout, canUndo: m.canUndo, canRedo: m.canRedo });
  if (m.reason === "sanitise") toast("Layout adjusted to limits");
  renderLayout();
};
on["layout.history"] = (m) => {
  Object.assign(S, { canUndo: m.canUndo, canRedo: m.canRedo });
  renderBar();
};
on.library = (m) => {
  S.library = m;
  if (S.pop?.kind === "menu") renderPop();
};
on["learn.state"] = ({ block }) => {
  S.learn = block;
  renderPiano();
  renderEd();
  renderStatus();
};
on["learn.bound"] = ({ block, note, replaced }) => {
  S.sel = note;
  toast(`Learned ${noteName(block)} → ${noteName(note)}${replaced ? " (replaced its Block)" : ""}`);
};
on.error = ({ message }) => toast(message);
on["midi.note"] = ({ note, on: down }) => {
  down ? S.held.add(note) : S.held.delete(note);
  lightKey(note);
};
on["midi.allNotesOff"] = () => {
  const was = [...S.held];
  S.held.clear();
  was.forEach(lightKey);
};

// Pitch meter ±48 st.
$("mtrack").insertAdjacentHTML("beforeend", [48, 36, 24, 12, 0, -12, -24, -36, -48]
  .map((st) => `<span class="m-tick" style="top:${(1 - st / 48) * 50}%">${st > 0 ? "+" + st : st}</span>`).join(""));
on.pitch = ({ semis, block }) => {
  const v = clamp(semis, -48, 48), top = v > 0 ? 50 - (v / 48) * 50 : 50, bot = v < 0 ? 50 + (v / 48) * 50 : 50;
  $("mfill").style.clipPath = `inset(${top}% 0 ${bot}% 0)`;
  $("mval").textContent = sgn(semis, 1);
  $("held").textContent = block >= 0 ? `${noteName(block)} ▶ ${sgn(semis, 2)} st` : `Base Pitch ${sgn(semis, 2)} st`;
};

fn("getVersion")().then((v) => v && ($("ver").title = v));

// Ticket 17: hand keyboard focus back to the host after each interaction (skip text fields, open selects).
const releaseFocus = fn("releaseFocus");
const typing = (el) => el.matches?.("input[type=text],input[type=number],textarea,[contenteditable]");
document.addEventListener("pointerup", (e) => { if (e.target.tagName !== "SELECT" && !typing(e.target)) releaseFocus(); });
document.addEventListener("change", (e) => { if (!typing(e.target)) releaseFocus(); });

send("ui.ready");
