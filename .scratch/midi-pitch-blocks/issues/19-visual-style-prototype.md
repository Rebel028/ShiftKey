# Visual style prototype

Type: prototype (HITL)
Status: resolved (2026-10-08)
Blocked by: 13

## Question

Which visual style does the editor use? Throwaway clickable HTML, 3 skins of the ticket-13 variant A (Keyboard-first) layout side by side via `?skin=`, all controls present incl. ones added after 13: Mix crossfade law (linear / equal-power) and dry alignment (on/off) toggles ("should look cool"), Quality Normal/High, Global Duration picker (1/64..1/1 ×S/D/T + 1–4 bars, or ms), pitch meter ±48 st. Asset: `prototypes/visual-style.html`.

## Answer

Prototype: `prototypes/visual-style.html` (skins a Hardware stompbox, b Flat minimal dark, c Neon synth). User: "looks super awesome" — **keep all three**, user-selectable **Theme** setting. Defaults (agent, not objected): theme is a per-user preference in `%APPDATA%\ShiftKey\settings.json` (not project state), default A, set via gear/settings popover in top bar. Fix: native `<select>` dropdowns showed light text on white — style `option` backgrounds per skin / `color-scheme: dark`.
