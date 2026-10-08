import { clamp, clone, esc, noteName, sgn, evalShape, fmtDur, knobInner, DGRID } from "./util.js";

// Block editor (ticket 23): breakpoint canvas, Shape picker, Amount, Duration override, Learn; Chromatic generator.
// Edits mutate S.layout in place, then the caller's commit(reason) sends the whole Layout (one layout.update per gesture).
export const AMT = { l: "Amount", step: 1, fineStep: 0.1, bi: 1, f: (v) => sgn(v, v % 1 ? 1 : 0) + " st" };
export const AMT_RANGE = { min: -24, max: 24 };
export const block = (S) => S.layout.bindings.find((b) => b.note === S.sel)?.block;
const shapeOf = (S, blk) => S.layout.shapes.find((s) => s.id === blk.shape);
export const usage = (l, id) => l.bindings.filter((b) => b.block.shape === id).length;
export const gcShapes = (l) => (l.shapes = l.shapes.filter((s) => usage(l, s.id)));
export const freeId = (l, base) => {
  let id = base;
  for (let i = 2; l.shapes.some((s) => s.id === id); i++) id = base + "-" + i;
  return id;
};

// Library pick: reuse a Layout Shape with the same curve, else copy it in under a free id (later library edits never touch the Layout).
const curveKey = (s) => JSON.stringify([s.points, s.tension]);
export function importShape(l, src) {
  const same = l.shapes.find((s) => curveKey(s) === curveKey(src));
  if (same) return same.id;
  const id = freeId(l, src.id);
  l.shapes.push({ id, name: src.name, points: clone(src.points), tension: clone(src.tension) });
  return id;
}

// Chromatic Layout (tickets 09/13): one Shape over lo..hi, Amount = interval from ref; notes beyond ±24 skipped. Returns Blocks written.
export function chromatic(l, { ref, lo, hi, shape, duration }) {
  let n = 0;
  for (let note = Math.min(lo, hi); note <= Math.max(lo, hi); note++) {
    const amount = note - ref;
    if (Math.abs(amount) > 24) continue;
    l.bindings = l.bindings.filter((b) => b.note !== note);
    l.bindings.push({ note, block: duration ? { shape, amount, duration: clone(duration) } : { shape, amount } });
    n++;
  }
  gcShapes(l);
  return n;
}

// Plot box. Semitones view plots value × Amount: flipped when Amount < 0, Amount 0 = normalized.
function geo(c, blk, semis) {
  const W = c.clientWidth, H = c.clientHeight, m = semis && blk.amount < 0 ? -1 : 1, L = 38, R = 10, T = 10, B = 12, w = W - L - R, h = H - T - B;
  return { W, H, m, X: (t) => L + t * w, Y: (v) => T + ((1 - v * m) / 2) * h, T: (x) => clamp((x - L) / w, 0, 1), V: (y) => clamp(m * (1 - (2 * (y - T)) / h), -1, 1) };
}
const handles = (sh, g) => sh.tension.map((_, i) => {
  const t0 = sh.points[i][0], t1 = sh.points[i + 1][0], tm = (t0 + t1) / 2;
  return t1 - t0 < 0.02 ? null : [g.X(tm), g.Y(evalShape(sh, tm))];
});

export function drawCurve(S, semis) {
  const c = document.querySelector("canvas.curve"), blk = block(S);
  if (!c || !blk || !c.clientWidth) return;
  const sh = shapeOf(S, blk), g = geo(c, blk, semis), dpr = devicePixelRatio || 1, x = c.getContext("2d");
  const cs = getComputedStyle(document.body), V = (n) => cs.getPropertyValue(n).trim(), s = semis ? Math.abs(blk.amount) : 0;
  c.width = g.W * dpr;
  c.height = g.H * dpr;
  x.scale(dpr, dpr);
  x.fillStyle = V("--scr");
  x.fillRect(0, 0, g.W, g.H);
  x.font = "10px " + V("--mono");
  x.textAlign = "right";
  x.textBaseline = "middle";
  x.lineWidth = 1;
  for (let i = 0; i <= 8; i++) {
    x.strokeStyle = V("--grid");
    x.beginPath(); x.moveTo(Math.round(g.X(i / 8)) + 0.5, g.Y(g.m)); x.lineTo(Math.round(g.X(i / 8)) + 0.5, g.Y(-g.m)); x.stroke();
  }
  for (const f of [1, 0.5, 0, -0.5, -1]) {
    const y = Math.round(g.Y(f * g.m)) + 0.5;
    x.strokeStyle = f ? V("--grid") : V("--zero");
    x.beginPath(); x.moveTo(g.X(0), y); x.lineTo(g.X(1), y); x.stroke();
    x.fillStyle = V("--dim");
    x.fillText(s ? sgn(f * s, (f * s) % 1 ? 1 : 0) : (f > 0 ? "+" : "") + f, g.X(0) - 5, y);
  }
  const path = () => { x.beginPath(); for (let i = 0; i <= 300; i++) x.lineTo(g.X(i / 300), g.Y(evalShape(sh, i / 300))); };
  path();
  x.lineTo(g.X(1), g.Y(0)); x.lineTo(g.X(0), g.Y(0)); x.closePath();
  x.fillStyle = V("--fill");
  x.fill();
  path();
  x.strokeStyle = V("--acc"); x.lineWidth = 2; x.lineJoin = "round"; x.shadowColor = V("--acc"); x.shadowBlur = +V("--glow") || 0;
  x.stroke();
  x.shadowBlur = 0;
  x.fillStyle = V("--hdl");
  for (const h of handles(sh, g)) if (h) { x.beginPath(); x.moveTo(h[0], h[1] - 5); x.lineTo(h[0] + 5, h[1]); x.lineTo(h[0], h[1] + 5); x.lineTo(h[0] - 5, h[1]); x.fill(); }
  for (const [t, v] of sh.points) {
    x.beginPath(); x.arc(g.X(t), g.Y(v), 4.5, 0, 7);
    x.fillStyle = V("--pt"); x.fill(); x.strokeStyle = V("--acc"); x.lineWidth = 2; x.stroke();
  }
  if (S.play?.block === S.sel) { // live playhead from pitch {block, pos}
    const pos = S.play.pos;
    x.strokeStyle = V("--acc2"); x.lineWidth = 1.5;
    x.beginPath(); x.moveTo(g.X(pos), g.Y(g.m)); x.lineTo(g.X(pos), g.Y(-g.m)); x.stroke();
    x.beginPath(); x.arc(g.X(pos), g.Y(evalShape(sh, pos)), 4, 0, 7); x.fillStyle = V("--acc2"); x.fill();
  }
}

const hitPoint = (sh, g, x, y) => sh.points.findIndex(([t, v]) => Math.hypot(g.X(t) - x, g.Y(v) - y) < 8);

// click empty = add point (≤ 64), drag point = move (x clamped between neighbours → equal times = vertical step), drag ◆ = tension.
export function curveDown(e, S, semis, commit) {
  const c = e.target, blk = block(S), sh = shapeOf(S, blk), p = sh.points, g = geo(c, blk, semis), r = c.getBoundingClientRect();
  const at = (ev) => [ev.clientX - r.left, ev.clientY - r.top], [x, y] = at(e);
  let hit = hitPoint(sh, g, x, y), changed = false;
  const hdl = hit < 0 ? handles(sh, g).findIndex((h) => h && Math.hypot(h[0] - x, h[1] - y) < 8) : -1;
  if (hit < 0 && hdl < 0) {
    const t = g.T(x), i = p.findIndex((q) => q[0] > t);
    if (i < 1 || p.length >= 64) return;
    p.splice(i, 0, [t, g.V(y)]);
    sh.tension.splice(i - 1, 1, sh.tension[i - 1] || 0, 0);
    hit = i;
    changed = true;
    drawCurve(S, semis);
  }
  const k0 = sh.tension[hdl] ?? 0, dir = hdl >= 0 && g.Y(p[hdl + 1][1]) > g.Y(p[hdl][1]) ? -1 : 1;
  const ac = new AbortController(), o = { signal: ac.signal };
  c.setPointerCapture(e.pointerId);
  c.addEventListener("pointermove", (ev) => {
    const [x2, y2] = at(ev), n = p.length;
    if (hit >= 0) p[hit] = [hit === 0 ? 0 : hit === n - 1 ? 1 : clamp(g.T(x2), p[hit - 1][0], p[hit + 1][0]), g.V(y2)];
    else sh.tension[hdl] = clamp(k0 + (dir * (y2 - y)) / 60, -1, 1);
    changed = true;
    drawCurve(S, semis);
  }, o);
  const up = () => { ac.abort(); if (changed) commit(hit >= 0 ? "point" : "tension"); };
  c.addEventListener("pointerup", up, o);
  c.addEventListener("pointercancel", up, o);
}

export function curveDbl(e, S, semis, commit) {
  const blk = block(S), sh = shapeOf(S, blk), g = geo(e.target, blk, semis), r = e.target.getBoundingClientRect();
  const i = hitPoint(sh, g, e.clientX - r.left, e.clientY - r.top);
  if (i <= 0 || i >= sh.points.length - 1) return; // endpoints stay; ≥ 2 points
  sh.points.splice(i, 1);
  sh.tension.splice(i, 1);
  commit("deletePoint");
}

const tgl = (act, cap, off, onTxt, on) => `<button class="tg${on ? " on" : ""}" data-act="${act}"><span class="tg-cap">${cap}</span>`
  + `<span class="tg-body"><span class="tg-led"></span><span class="tg-track"><span class="tg-thumb"></span></span></span>`
  + `<span class="tg-val"><i class="off">${off}</i><i class="on">${onTxt}</i></span></button>`;

export function edHtml(S, semis) {
  const n = S.sel, l = S.layout, blk = n != null && block(S);
  if (n == null) return `<div class="ed-empty">Click a key to select it</div>`;
  if (!blk) return `<div class="ed-empty"><div class="blk-note">${noteName(n)}<small>note ${n}</small></div><div>No Block on this key</div>`
    + `<button class="btn" data-act="add">+ New Block</button><small>Instant · +2 st</small></div>`;
  const sh = shapeOf(S, blk), u = usage(l, blk.shape), armed = S.learn === n, gd = l.globalDuration;
  const chip = (act, i, name, on, extra = "") => `<button class="btn${on ? " on" : ""}" data-act="${act}" data-i="${esc(i)}">${esc(name)}${extra}</button>`;
  return `<div class="ed-l"><div class="ed-h"><span class="lbl">Shape</span><input class="nm" data-shname value="${esc(sh.name)}" maxlength="40" spellcheck="false">`
    + (u > 1 ? `<span class="badge">used by ${u} Blocks</span><button class="btn sm" data-act="unique">Make unique</button>` : "")
    + (semis && blk.amount < 0 ? `<span class="badge">mirrored</span>` : "") + `</div>`
    + `<canvas class="curve"></canvas>`
    + `<div class="hint">click = add point · drag = move · double-click = delete · ◆ drag = tension<span class="sp"></span><span class="pc">${sh.points.length}/64</span></div></div>`
    + `<div class="ed-r"><div class="blk-h"><div class="blk-note">${noteName(n)}<small>note ${n}</small></div><span class="sp"></span>`
    + `<button class="btn${armed ? " armed" : ""}" data-act="learn">${armed ? "Learning… play a note" : "Learn"}</button>`
    + `<button class="btn" data-act="del" title="Delete this Block (undoable)">Delete</button></div>`
    + `<div class="row"><div class="knob" data-k="amount" title="drag ↕ · Shift = fine · double-click = +2">${knobInner(AMT, blk.amount, AMT_RANGE)}</div>`
    + `<div class="durf"><span class="lbl">Duration</span><label class="chk"><input type="checkbox" data-act="useGlobal"${blk.duration ? "" : " checked"}> use global (${fmtDur(gd)})</label>`
    + `<button class="btn" data-act="dur" data-t="block"${blk.duration ? "" : " disabled"}>${fmtDur(blk.duration || gd)} ▾</button></div>`
    + tgl("ytog", "Y axis", "Norm", "Semi", semis) + `</div>`
    + `<div><span class="lbl">Layout Shapes</span><div class="chips">${l.shapes.map((s) => chip("shape", s.id, s.name, s.id === blk.shape, `<small> ${usage(l, s.id)}</small>`)).join("")}</div></div>`
    + `<div><span class="lbl">Factory (copies in)</span><div class="chips fac">${S.library.factoryShapes.map((s, i) => chip("fshape", i, "+ " + s.name)).join("")}</div></div>`
    + `<div><span class="lbl">User library</span><div class="chips fac">${(S.library.shapes || []).map((s, i) => chip("ushape", i, "+ " + s.name)).join("")}`
    + `<button class="btn" data-act="saveShape" title="Save this Shape to the user library">Save Shape…</button><button class="btn" data-act="importShape">Import…</button></div></div>`
    + `</div>`;
}

// Chromatic generator dialog body (Layout menu).
export function chromHtml(S) {
  const ref = S.sel ?? 48, notes = (v) => Array.from({ length: 128 }, (_, i) => `<option value="${i}"${i === v ? " selected" : ""}>${noteName(i)} (${i})</option>`).join("");
  const shapes = S.layout.shapes.map((s) => `<option value="l:${esc(s.id)}">${esc(s.name)}</option>`).join("")
    + S.library.factoryShapes.map((s, i) => `<option value="f:${i}">${esc(s.name)} (factory)</option>`).join("");
  const durs = `<option value="">Global (${fmtDur(S.layout.globalDuration)})</option>`
    + DGRID.map((g) => `<option value='{"num":${g[1]},"den":${g[2]}}'>${g[0]}</option>`).join("")
    + [1, 2, 3, 4].map((b) => `<option value='{"bars":${b}}'>${b} bar${b > 1 ? "s" : ""}</option>`).join("");
  const f = (lbl, id, opts) => `<label class="cf"><span class="lbl">${lbl}</span><select id="${id}">${opts}</select></label>`;
  return `<span class="lbl" style="font-size:11px">Chromatic generator</span>`
    + f("Reference (±0)", "c-ref", notes(ref)) + f("Low note", "c-lo", notes(Math.max(0, ref - 12))) + f("High note", "c-hi", notes(Math.min(127, ref + 12)))
    + f("Shape", "c-shape", shapes) + f("Duration", "c-dur", durs)
    + `<small class="hint">Amount = interval from reference; notes beyond ±24 skipped; replaces Blocks in range.</small>`
    + `<div class="row"><span class="sp"></span><button class="btn" data-act="pclose">Cancel</button><button class="btn on" data-act="chromGo">Generate</button></div>`;
}

{ // self-check: chromatic Amounts, ±24 skip, replace in range, orphan Shape GC
  const l = { shapes: [{ id: "a" }, { id: "b" }], bindings: [{ note: 60, block: { shape: "b", amount: 5 } }] };
  const n = chromatic(l, { ref: 60, lo: 30, hi: 62, shape: "a" });
  console.assert(n === 27 && l.bindings.find((b) => b.note === 36).block.amount === -24 && l.bindings.find((b) => b.note === 60).block.amount === 0
    && l.shapes.length === 1, "chromatic");
  const k = { shapes: [{ id: "instant", name: "Instant", points: [[0, 1], [1, 1]], tension: [0] }], bindings: [] };
  console.assert(importShape(k, { id: "instant", name: "I", points: [[0, 1], [1, 1]], tension: [0] }) === "instant"
    && importShape(k, { id: "instant", name: "I", points: [[0, 0], [1, 1]], tension: [0] }) === "instant-2", "importShape");
}
