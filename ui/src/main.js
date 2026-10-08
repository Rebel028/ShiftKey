import "./style.css";
import { on, send, fn } from "./bridge.js";
import { clamp, clone, esc, noteName, isBlack, sgn, thumb, knobInner, DGRID, fmtDur, sameDur } from "./util.js";
import { AMT, AMT_RANGE, block, edHtml, drawCurve, curveDown, curveDbl, chromHtml, chromatic, importShape, gcShapes, freeId } from "./blockEditor.js";

// UI shell (ticket 22): top bar, piano strip, pitch meter, popovers. Block editor: blockEditor.js (ticket 23).
const $ = (id) => document.getElementById(id);
const S = {
  p: {}, info: {}, layout: { globalDuration: { num: 1, den: 8 }, shapes: [], bindings: [] }, library: { layouts: [], factoryShapes: [] },
  learn: -1, canUndo: false, canRedo: false, sel: null, held: new Set(), dragging: null, pop: null, settings: {}, play: null,
};
const LO = 36, HI = 83; // piano: C2..B5
const binding = (n) => S.layout.bindings.find((b) => b.note === n);
const shapeOf = (id) => S.layout.shapes.find((s) => s.id === id);
const semiView = () => S.settings.yAxis !== "norm"; // Block editor Y axis: Semitones (default) | Normalized, per-user setting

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
  if (KN[id]) $("k-" + id).innerHTML = knobInner(KN[id], S.p[id], S.info[id]);
  else if (TG[id]) $("t-" + id).classList.toggle("on", S.p[id] > 0.5);
  else if (SEL.includes(id)) $(id).value = S.p[id];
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

// Knob: vertical drag (200 px = full range, Shift = 4x finer + fine step), double-click = default.
// Params: one gesture per drag. Block Amount: preview while dragging, one layout.update on release.
document.addEventListener("pointerdown", (e) => {
  if (e.target.matches("canvas.curve")) return curveDown(e, S, semiView(), commitCurve);
  const el = e.target.closest(".knob");
  if (!el) return;
  const id = el.dataset.k, amt = id === "amount", d = amt ? AMT : KN[id], rng = amt ? AMT_RANGE : S.info[id], blk = amt && block(S);
  let acc = amt ? blk.amount : S.p[id], y = e.clientY, changed = false;
  el.setPointerCapture(e.pointerId);
  if (!amt) {
    S.dragging = id;
    send("param.gesture", { id, begin: true });
  }
  const ac = new AbortController(), o = { signal: ac.signal };
  el.addEventListener("pointermove", (ev) => {
    acc = clamp(acc + ((y - ev.clientY) * (rng.max - rng.min)) / (ev.shiftKey ? 800 : 200), rng.min, rng.max);
    y = ev.clientY;
    const step = ev.shiftKey && d.fineStep ? d.fineStep : d.step;
    const v = +clamp(Math.round(acc / step) * step, rng.min, rng.max).toFixed(3);
    if (!amt) return v !== S.p[id] && setParam(id, v, false);
    if (v === blk.amount) return;
    blk.amount = v;
    changed = true;
    el.innerHTML = knobInner(AMT, v, AMT_RANGE);
    drawCurve(S, semiView());
    renderPiano();
  }, o);
  const up = () => {
    ac.abort();
    if (amt) return changed && commit("amount");
    send("param.gesture", { id, begin: false });
    S.dragging = null;
  };
  el.addEventListener("pointerup", up, o);
  el.addEventListener("pointercancel", up, o);
});
document.addEventListener("dblclick", (e) => {
  if (e.target.matches("canvas.curve")) return curveDbl(e, S, semiView(), commitCurve);
  const el = e.target.closest(".knob");
  if (el?.dataset.k === "amount") editLayout("amount", () => (block(S).amount = 2));
  else if (el) setParam(el.dataset.k, S.info[el.dataset.k].default);
});
for (const id of SEL) $(id).addEventListener("change", (e) => setParam(id, Number(e.target.value)));

// ---------- Layout ----------
// S.layout is edited in place, then sent whole; native owns undo (one entry per layout.update).
function commit(reason) {
  send("layout.update", { reason, layout: S.layout });
  renderLayout();
}
const commitCurve = (reason) => { // canvas edits: keep the canvas element (double-click needs it), redraw only
  send("layout.update", { reason, layout: S.layout });
  renderPiano();
  $("ed").querySelector(".pc").textContent = shapeOf(block(S).shape).points.length + "/64";
  drawCurve(S, semiView());
};
function editLayout(reason, change) {
  change(S.layout);
  commit(reason);
}
const INSTANT = { id: "instant", name: "Instant", points: [[0, 1], [1, 1]], tension: [0] };
const addBlock = (note) => editLayout("add", (l) => { // new Block defaults (ticket 13): Instant (reused if in Layout), +2
  l.bindings.push({ note, block: { shape: importShape(l, S.library.factoryShapes.find((s) => s.id === "instant") || INSTANT), amount: 2 } });
});
const setShape = (src) => editLayout("shape", (l) => {
  block(S).shape = typeof src === "string" ? src : importShape(l, src);
  gcShapes(l);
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
      + (sh ? thumb(sh, semiView() ? b.block.amount : 1, Math.max(4, Math.floor(w - (bl ? 5 : 8))), bl ? 9 : 12) + `<span class="kamt">${sgn(b.block.amount)}</span>` : "")
      + (!bl && n % 12 === 0 ? `<span class="kname">${noteName(n)}</span>` : "") + "</div>";
  }
  el.innerHTML = o;
}
// Ticket 25: pressing a key plays it (native merges into the MIDI path); release / leaving the key / blur = off. Click still selects.
let audition = null;
const auditionOff = () => audition !== null && (send("note", { note: audition, on: false }), (audition = null));
document.addEventListener("pointerdown", (e) => {
  const k = e.button === 0 && e.target.closest(".key");
  if (!k) return;
  auditionOff();
  send("note", { note: (audition = +k.dataset.n), on: true });
  k.addEventListener("pointerleave", auditionOff, { once: true });
});
for (const t of ["pointerup", "pointercancel"]) document.addEventListener(t, auditionOff);
window.addEventListener("blur", auditionOff);
const lightKey = (n) => document.querySelector(`.key[data-n="${n}"]`)?.classList.toggle("held", S.held.has(n));

function renderEd() {
  $("ed").innerHTML = edHtml(S, semiView());
  drawCurve(S, semiView());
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
    const cur = durOf(p.t), cell = (lbl, d) => `<button class="btn${sameDur(d, cur) ? " on" : ""}" data-act="dset" data-d='${JSON.stringify(d)}'>${lbl}</button>`;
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
      + `<span class="sp"></span><span class="lbl" style="align-self:center">${p.t === "block" ? "Block" : "Global"} Duration</span></div>` + body;
  } else if (p.kind === "menu") {
    const presets = S.library.layouts.map((n) => `<button class="btn" data-act="preset" data-name="${esc(n)}">${esc(n)}</button>`).join("") || `<button class="btn" disabled>(none saved)</button>`;
    body = `<span class="lbl">Name</span><input class="nm" data-lname value="${esc(S.layout.name ?? "")}" maxlength="60" spellcheck="false">`
      + `<span class="lbl">Presets</span>${presets}<hr><button class="btn" data-act="import">Import Layout…</button><button class="btn" data-act="export">Export Layout…</button>`
      + `<hr><button class="btn" data-act="chrom">Chromatic generator…</button>`;
  } else if (p.kind === "chrom") {
    body = chromHtml(S);
  } else {
    body = `<span class="lbl">Theme</span>` + Object.entries(THEMES).map(([k, l]) => `<button class="btn${S.settings.theme === k ? " on" : ""}" data-act="theme" data-t="${k}">${l}</button>`).join("");
  }
  el.innerHTML = `<div class="pop${p.kind === "dur" ? "" : p.kind === "chrom" ? " dlg" : " menu"}" style="left:${p.x}px;top:${p.y}px">${body}</div>`;
}
const durOf = (t) => (t === "block" && block(S)?.duration) || S.layout.globalDuration;
function openPop(kind, anchor) {
  const t = anchor.dataset.t || "global";
  if (S.pop?.kind === kind && S.pop.t === t) return (S.pop = null);
  const r = anchor.getBoundingClientRect(), w = kind === "dur" ? 270 : 200, d = durOf(t);
  S.pop = { kind, t, tab: d.ms != null ? "ms" : d.bars ? "bars" : "note", x: clamp(r.left, 8, innerWidth - w - 8), y: r.bottom + 260 > innerHeight ? Math.max(8, r.top - 264) : r.bottom + 4 };
}
const setDur = (d, t = S.pop?.t) => t === "block"
  ? editLayout("duration", () => (block(S).duration = d))
  : editLayout("globalDuration", (l) => (l.globalDuration = d));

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
  renderPiano();
  renderEd();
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
    case "dset": { const t = S.pop.t; S.pop = null; setDur(JSON.parse(el.dataset.d), t); break; }
    case "preset": S.pop = null; send("layout.loadPreset", { name: el.dataset.name }); break;
    case "import": S.pop = null; send("layout.import"); break;
    case "export": S.pop = null; send("layout.export", { name: S.layout.name }); break;
    case "theme": applyTheme(el.dataset.t); fn("setSettings")(S.settings); break;
    case "key": S.sel = +el.dataset.n; renderPiano(); renderEd(); return;
    case "add": return addBlock(S.sel);
    case "chrom": S.pop = { kind: "chrom", x: Math.max(8, innerWidth / 2 - 160), y: 70 }; break;
    case "pclose": S.pop = null; break;
    case "chromGo": {
      const v = (id) => $(id).value, sv = v("c-shape"), dur = v("c-dur") ? JSON.parse(v("c-dur")) : null;
      let n = 0;
      S.pop = null;
      editLayout("chromatic", (l) => {
        const shape = sv.startsWith("f:") ? importShape(l, S.library.factoryShapes[+sv.slice(2)]) : sv.slice(2);
        n = chromatic(l, { ref: +v("c-ref"), lo: +v("c-lo"), hi: +v("c-hi"), shape, duration: dur });
      });
      toast(`Chromatic: ${n} Blocks written`);
      break;
    }
    case "del":
      if (S.learn === S.sel) send("learn.cancel");
      return editLayout("delete", (l) => {
        l.bindings = l.bindings.filter((b) => b.note !== S.sel);
        gcShapes(l);
      });
    case "shape": return setShape(el.dataset.i);
    case "fshape": return setShape(S.library.factoryShapes[+el.dataset.i]);
    case "ushape": return setShape(S.library.shapes[+el.dataset.i]);
    case "unique": return editLayout("makeUnique", (l) => {
      const b = block(S), sh = shapeOf(b.shape), id = freeId(l, sh.id);
      l.shapes.push({ ...clone(sh), id, name: sh.name + " ′" });
      b.shape = id;
    });
    case "saveShape": return send("shape.export", { shape: shapeOf(block(S).shape) });
    case "importShape": return send("shape.import");
    case "useGlobal": return editLayout("duration", () => {
      const b = block(S);
      if (b.duration) delete b.duration;
      else b.duration = clone(S.layout.globalDuration);
    });
    case "ytog":
      S.settings.yAxis = semiView() ? "norm" : "semis";
      fn("setSettings")(S.settings);
      renderPiano();
      return renderEd();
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
  const ds = e.target.dataset;
  if ("ms" in ds) setDur({ ms: clamp(Math.round(+e.target.value) || 10, 1, 10000) });
  else if ("shname" in ds) editLayout("renameShape", () => (shapeOf(block(S).shape).name = e.target.value.trim() || "Shape"));
  else if ("lname" in ds) editLayout("rename", (l) => (l.name = e.target.value.trim() || "Init"));
});
document.addEventListener("input", (e) => {
  if ("ms" in e.target.dataset) for (const i of document.querySelectorAll("[data-ms]")) if (i !== e.target) i.value = e.target.value;
});
addEventListener("resize", () => {
  renderPiano();
  drawCurve(S, semiView());
});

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
  renderEd();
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
on.pitch = ({ semis, block, pos }) => {
  const was = S.play?.block === S.sel;
  S.play = block >= 0 ? { block, pos } : null;
  if (was || block === S.sel) drawCurve(S, semiView());
  const v = clamp(semis, -48, 48), top = v > 0 ? 50 - (v / 48) * 50 : 50, bot = v < 0 ? 50 + (v / 48) * 50 : 50;
  $("mfill").style.clipPath = `inset(${top}% 0 ${bot}% 0)`;
  $("mval").textContent = sgn(semis, 1);
  $("held").textContent = block >= 0 ? `${noteName(block)} ▶ ${sgn(semis, 2)} st` : `Base Pitch ${sgn(semis, 2)} st`;
};

fn("getVersion")().then((v) => v && ($("ver").title = v));

// Ticket 17: hand keyboard focus back to the host after each interaction (skip text fields, open selects).
const releaseFocus = fn("releaseFocus");
// Text fields keep focus while typing (an <input> without a type attribute is a text field too); Enter commits and hands back.
const typing = (el) => el.matches?.("input:not([type]),input[type=text],input[type=number],textarea,[contenteditable]");
document.addEventListener("pointerup", (e) => { if (e.target.tagName !== "SELECT" && !typing(e.target)) releaseFocus(); });
document.addEventListener("change", (e) => { if (!typing(e.target)) releaseFocus(); });
document.addEventListener("keydown", (e) => {
  if (e.key !== "Enter" || !typing(e.target)) return;
  e.target.blur(); // fires change -> commit
  releaseFocus();
});

send("ui.ready");
