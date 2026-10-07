import * as Juce from "@juce-framework/webview";

// Engine select
const engine = Juce.getComboBoxState("engine");
const engineEl = document.getElementById("engine");
const renderEngineChoices = () => {
  engineEl.innerHTML = "";
  engine.properties.choices.forEach((c, i) => engineEl.add(new Option(c, i)));
  engineEl.value = engine.getChoiceIndex();
};
engine.propertiesChangedEvent.addListener(renderEngineChoices);
engine.valueChangedEvent.addListener(() => (engineEl.value = engine.getChoiceIndex()));
engineEl.addEventListener("change", () => engine.setChoiceIndex(Number(engineEl.value)));
renderEngineChoices();

// Pitch slider
const pitch = Juce.getSliderState("pitch");
const slider = document.getElementById("pitch");
const pitchVal = document.getElementById("pitchVal");
const renderPitch = () => {
  slider.value = pitch.getNormalisedValue();
  pitchVal.textContent = pitch.getScaledValue().toFixed(2);
};
slider.addEventListener("input", () => pitch.setNormalisedValue(slider.valueAsNumber));
slider.addEventListener("pointerdown", () => pitch.sliderDragStarted());
slider.addEventListener("pointerup", () => pitch.sliderDragEnded());
slider.addEventListener("dblclick", () => pitch.setNormalisedValue(0.5));
pitch.valueChangedEvent.addListener(renderPitch);
renderPitch();

// Formant toggle
const formant = Juce.getToggleState("formant");
const formantEl = document.getElementById("formant");
formant.valueChangedEvent.addListener(() => (formantEl.checked = formant.getValue()));
formantEl.addEventListener("change", () => formant.setValue(formantEl.checked));
formantEl.checked = formant.getValue();

Juce.getNativeFunction("getVersion")().then((v) => (document.getElementById("ver").textContent = v));

window.__JUCE__.backend.addEventListener("midi", ({ note, count }) => {
  document.getElementById("note").textContent = note < 0 ? "–" : note;
  document.getElementById("count").textContent = count;
});
