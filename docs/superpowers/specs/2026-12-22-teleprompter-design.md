# Teleprompter for Omarchy

## Goal

Read a script while looking close to the webcam. The teleprompter is one compact, draggable window that can temporarily cover the existing QuickShell top bar. It must not hide, resize, or reconfigure the bar or reserve new desktop space. Closing the prompt immediately reveals whatever was beneath it.

## First version

- Launch a standalone app named Teleprompter. Start at the top center of the primary display; drag by a dedicated handle to align the strip with the webcam anywhere on that display. Use Qt's primary screen and fall back to the first screen Qt reports if no primary is available. This installation has one connected display, `eDP-1`; output switching, cross-monitor dragging, and restoring the last position are out of scope for v1.
- Use one window: expand it to paste or edit plain text and collapse it to read. If no script exists, open the expanded editor; otherwise reopen collapsed and paused at the start. Expanding pauses playback. An unchanged script preserves the current reading position on collapse; an edited script starts from the beginning, paused.
- The compact strip shows large, wrapped text over an opaque, high-contrast background. Controls on the strip: play/pause, restart, speed, edit, close. An empty or whitespace-only script cannot be played. Restart returns to the start and pauses. At the end it stops without looping. Speed changes take effect without jumping, and playback continues when another app has focus.
- Keep one local draft and the last speed across launches. Save to per-user app data, with no network, script library, or sync. No microphone, voice following, global shortcuts, or protection from display capture. Display shares and recordings may show the prompt.

## Approaches

- **Selected: standalone C++/Qt Quick app with LayerShellQt.** Fits Omarchy's launcher and app conventions and does not depend on QuickShell to run. Use the Wayland layer-shell overlay layer, exclusive zone `-1`, and top/left anchoring on the chosen output. Update margins in output logical coordinates for drag; keep the surface itself compact so it cannot block input outside the strip. Use no keyboard interactivity in reading mode and on-demand interactivity while editing. Do not use the ordinary window move request for a layer surface. Clamp placement and both window sizes to the output; prefer keeping the strip's top-left stable during expansion when it fits.
- **Considered: separate QuickShell overlay process.** Its masked panel makes in-surface dragging simpler, but would tie the app to QuickShell. A normal floating Wayland window is not an alternative for the primary requirement: always-on-top window hints do not put it above the bar's layer.

## Verification

- Start with a live compositor check of the compact layer surface. On the current Omarchy/Hyprland desktop, verify that it can be dragged smoothly across the bar at 1.25× scale, covers the bar, leaves the bar's reserved area unchanged, and restores access to the covered part on close. Confirm clicks outside the strip reach the desktop underneath. Verify both that clicking the playback controls leaves other apps' keyboard focus alone and that the editor accepts keyboard input when activated. If direct margin updates cannot deliver stable drag on this setup, report that result before changing the selected approach.
- Test the playback state transitions, speed changes, local persistence, and edit-to-read flow. Offscreen Qt tests cover state and UI; the layering, focus and drag acceptance criteria require running on Hyprland.
- Build and verify locally, then install the launcher entry for the current user. No user shell configuration changes or upstream packaging in v1.
