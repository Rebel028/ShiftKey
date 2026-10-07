import * as Juce from "@juce-framework/webview";

const gain = Juce.getSliderState("gain");
const slider = document.getElementById("gain");
const gainVal = document.getElementById("gainVal");

const render = () => {
  slider.value = gain.getNormalisedValue();
  gainVal.textContent = gain.getScaledValue().toFixed(1);
};
slider.addEventListener("input", () => gain.setNormalisedValue(slider.valueAsNumber));
slider.addEventListener("pointerdown", () => gain.sliderDragStarted());
slider.addEventListener("pointerup", () => gain.sliderDragEnded());
gain.valueChangedEvent.addListener(render);
render();

Juce.getNativeFunction("getVersion")().then((v) => (document.getElementById("ver").textContent = v));

window.__JUCE__.backend.addEventListener("midi", ({ note, count }) => {
  document.getElementById("note").textContent = note < 0 ? "–" : note;
  document.getElementById("count").textContent = count;
});
