# Teleprompter

![Teleprompter reading mode, with a large script above the playback controls](docs/reading.png)

A standalone Qt teleprompter for Omarchy and Hyprland. Drag it under your webcam, even over the QuickShell bar. It covers only its own rectangle, does not change the bar or its reserved space, and keeps scrolling while you use another app.

1. Open **Teleprompter** from the launcher. Drag the grip in the bottom row to position it.
2. Paste or type your script. Set **Reading width** to control how soon lines wrap, then choose **Read**. The text scrolls smoothly through a two-line area at the top of the strip.
3. Choose **Play**, use **− / +** to change scroll speed, and use **Pause** or **Restart** as needed. **Edit** pauses playback, and **Close** reveals the bar again.

| Shortcut | Action |
| --- | --- |
| Ctrl+Enter | Switch from the editor to reading mode |
| Ctrl+W or Ctrl+Q | Close while the editor has focus |

The app keeps one draft, the last speed, and the reading width in local app data (`~/.local/share/teleprompter/draft.json` by default). It reopens paused. If a draft cannot be read or was changed in another instance, the app leaves the original alone. Copy unsaved text from the editor before reopening; if the original is corrupt, move it aside to start a fresh draft. Display shares and recordings can show the strip. The app does not use the microphone or network.

## Build and install

Requires Hyprland, Qt 6 with Qt Quick and Wayland, LayerShellQt, and CMake. The first version stays on the primary display.

```sh
bin/test
cmake --install build --prefix ~/.local
```

The tests exercise the backend and real QML window offscreen. Check stacking, drag, and focus on a running Hyprland session.
