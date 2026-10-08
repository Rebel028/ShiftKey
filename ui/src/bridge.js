import * as Juce from "@juce-framework/webview";

// Bridge (tickets 20/21): one "sk" event each way, payload { type, ... }. Handlers keyed by type.
export const on = {};
const native = window.__JUCE__.initialisationData.__juce__functions.includes("getVersion");
const dispatch = (m) => on[m.type]?.(m);

export const send = native
  ? (type, msg = {}) => window.__JUCE__.backend.emitEvent("sk", { type, ...msg })
  : (type, msg = {}) => mock(type, msg);
if (native) window.__JUCE__.backend.addEventListener("sk", dispatch);

// Native functions (getVersion, releaseFocus, getSettings, setSettings); no-ops in a plain browser.
export const fn = (name) => (native ? Juce.getNativeFunction(name) : async () => (name === "getSettings" ? {} : undefined));

// ponytail: browser-only mock (npm run dev without the plugin) so the page renders; just enough to click around.
function mock(type, msg) {
  const reply = (m) => setTimeout(() => dispatch(m));
  if (type === "ui.ready") {
    const info = (name, min, max, def, choices) => ({ name, min, max, default: def, automatable: true, ...(choices && { choices }) });
    reply({
      type: "state.full",
      params: { basePitch: 0, fine: 0, mix: 1, formant: 0, engine: 0, midiChannel: 0, mixLaw: 0, dryAlign: 1, quality: 0 },
      paramInfo: {
        basePitch: info("Base Pitch", -24, 24, 0), fine: info("Fine", -100, 100, 0), mix: info("Mix", 0, 1, 1),
        formant: info("Formant", 0, 1, 0), dryAlign: info("Dry Alignment", 0, 1, 1),
        engine: info("Engine", 0, 5, 0, ["Signalsmith", "Signalsmith LowLat", "Rubber Band", "Mono fat1", "Mono fat1 Fast", "Mono PSOLA"]),
        midiChannel: info("MIDI Channel", 0, 16, 0, ["Omni", ...Array.from({ length: 16 }, (_, i) => String(i + 1))]),
        mixLaw: info("Mix Law", 0, 1, 0, ["Linear", "Equal Power"]), quality: info("Quality", 0, 1, 0, ["Normal", "High"]),
      },
      layout: { version: 1, name: "Mock", globalDuration: { num: 1, den: 8 },
        shapes: [{ id: "linear", name: "Linear", points: [[0, 0], [1, 1]], tension: [0] }, { id: "up-down", name: "Up-down", points: [[0, 0], [0.5, 1], [1, 0]], tension: [0, 0] }],
        bindings: [{ note: 48, block: { shape: "linear", amount: 12 } }, { note: 52, block: { shape: "up-down", amount: -5, duration: { ms: 250 } } }] },
      learn: -1, canUndo: false, canRedo: false,
      library: { layouts: ["Mock preset"], shapes: [], factoryShapes: [] },
    });
  } else if (type === "layout.update") reply({ type: "layout.history", canUndo: true, canRedo: false });
  else if (type === "learn.arm" || type === "learn.cancel") reply({ type: "learn.state", block: type === "learn.arm" ? msg.block : -1 });
}
