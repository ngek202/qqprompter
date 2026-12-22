# QQprompter

![Teleprompter reading mode, with a large script above the playback controls](docs/reading.png)

A standalone Qt teleprompter for Omarchy and Hyprland. Drag it under your webcam, even over the QuickShell bar. It covers only its own rectangle, does not change the bar or its reserved space, and keeps scrolling while you use another app.

1. Click the **QQprompter** document icon on the Omarchy bar, or open **QQprompter** from the launcher. Drag the grip in the bottom row to position it.
2. Paste or type your script. Set **Reading width** to control how soon lines wrap, then choose **Read**. The text scrolls smoothly through a two-line area at the top of the strip.
3. Choose **Play**, use **− / +** to change scroll speed, and use **Pause** or **Restart** as needed. **Edit** pauses playback, and **Close** reveals the bar again.

Click the bar icon again to hide and pause the reader. The next click brings it back at the same scroll position, still paused. Unfinished edits stay in the editor while it’s hidden. The launcher always shows the reader rather than toggling it. If the strip covers the icon, use **Close** to reveal the bar or drag the strip out of the way.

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

The tests exercise the backend, single-instance command routing, and real QML window offscreen. Check stacking, drag, and focus on a running Hyprland session.

## Add the Omarchy bar button

The plugin requires the QQprompter app built and installed above; the widget does not install the app for you. From this checkout on Omarchy:

```sh
omarchy plugin validate .
plugin_dir="${XDG_CONFIG_HOME:-$HOME/.config}/omarchy/plugins/io.github.ngek202.qqprompter"
install -Dm644 manifest.json "$plugin_dir/manifest.json"
install -Dm644 BarWidget.qml "$plugin_dir/BarWidget.qml"
install -Dm644 i18n/en.json "$plugin_dir/i18n/en.json"
install -Dm644 i18n/da.json "$plugin_dir/i18n/da.json"
omarchy-shell shell reloadPlugins
omarchy bar put io.github.ngek202.qqprompter --section right
```

The widget does not need a separate QuickShell instance. To hide the button without uninstalling it, run `omarchy plugin disable io.github.ngek202.qqprompter`. To remove it, run `omarchy plugin remove io.github.ngek202.qqprompter`. Neither command deletes the app or its draft.
