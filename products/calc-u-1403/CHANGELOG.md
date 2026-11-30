# Changelog

## [0.1.0] - work in progress
- **First version.** Calc-U-1403 emulates the Sharp PC-1403H and PC-1403 on the library it shares with Calc-U-59 and Calc-U-1600, each model with its own faceplate.
- **Desktop app (Qt).** The PC-1403H and the PC-1403 in a window on macOS, Windows and Linux: its faceplate with the keys under the pointer and the host keyboard (Shift tapped on its own presses SHIFT), its dot-matrix display with every status symbol, Load Preset…, Settings, About, and presets opened by a drop or Open With; Help is not there yet.
- **Web app.** The PC-1403H and the PC-1403 in the browser: the full app, the demo for embedding and the mobile app (installable, works offline), with the same faceplate, host keyboard, display, Load Preset…, Settings and About; Help is not there yet.
- **Display while a program runs.** Each dot and status symbol darkens and clears as the liquid crystal follows how long it is lit, as on a real PC-1403H: BUSY stays steady while the program runs, and what the program shows only for moments is very faint.
- **POWER switch.** A click or tap on the faceplate's POWER switch slides it to OFF or back to ON, in the desktop app and on the Web: OFF switches the calculator off once it waits for a key, ON starts it again with its programs and data kept; presets and the harness set it with `switch: power off` / `on`.
