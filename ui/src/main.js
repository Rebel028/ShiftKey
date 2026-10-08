import * as Juce from "@juce-framework/webview";

// Bridge (ticket 20): one "sk" event each way, payload { type, ... }.
const send = (type, msg = {}) => window.__JUCE__.backend.emitEvent("sk", { type, ...msg });
const handlers = {};
window.__JUCE__.backend.addEventListener("sk", (m) => handlers[m.type]?.(m));

// ponytail: basic panel only (engine, Base Pitch, Formant); tickets 22/23 build the real UI on this bridge.
const engineEl = document.getElementById("engine");
const slider = document.getElementById("pitch");
const pitchVal = document.getElementById("pitchVal");
const formantEl = document.getElementById("formant");
const show = {
  engine: (v) => (engineEl.value = v),
  basePitch: (v) => ((slider.value = v), (pitchVal.textContent = v)),
  formant: (v) => (formantEl.checked = v > 0.5),
};
handlers["state.full"] = ({ params, paramInfo }) => {
  engineEl.innerHTML = "";
  paramInfo.engine.choices.forEach((c, i) => engineEl.add(new Option(c, i)));
  Object.entries(params).forEach(([id, v]) => show[id]?.(v));
};
handlers["param.changed"] = ({ id, value }) => show[id]?.(value);

engineEl.addEventListener("change", () => send("param.set", { id: "engine", value: Number(engineEl.value) }));
slider.addEventListener("input", () => send("param.set", { id: "basePitch", value: slider.valueAsNumber }));
slider.addEventListener("pointerdown", () => send("param.gesture", { id: "basePitch", begin: true }));
slider.addEventListener("pointerup", () => send("param.gesture", { id: "basePitch", begin: false }));
slider.addEventListener("dblclick", () => send("param.set", { id: "basePitch", value: 0 }));
formantEl.addEventListener("change", () => send("param.set", { id: "formant", value: formantEl.checked ? 1 : 0 }));

handlers["midi.note"] = ({ note, on }) => on && (document.getElementById("note").textContent = note);
handlers.pitch = ({ semis }) => (document.getElementById("semis").textContent = semis.toFixed(2));

Juce.getNativeFunction("getVersion")().then((v) => (document.getElementById("ver").textContent = v));

// Ticket 17: hand keyboard focus back to the host after each interaction (skip text fields, open selects).
const releaseFocus = Juce.getNativeFunction("releaseFocus");
const typing = (el) => el.matches?.("input[type=text],input[type=number],textarea,[contenteditable]");
document.addEventListener("pointerup", (e) => { if (e.target.tagName !== "SELECT" && !typing(e.target)) releaseFocus(); });
document.addEventListener("change", (e) => { if (!typing(e.target)) releaseFocus(); });

send("ui.ready");
