# QQprompter: Omarchy bar button

## Goal

Rename Teleprompter to **QQprompter** and make the top QuickShell bar its primary entry point on Omarchy. Keep the existing near-webcam reader: two-line smooth scrolling, adjustable reading width and speed, drag grip, and editor. The strip stays visible when you switch apps and can still sit over the bar without moving it.

## Approach

The user chose a native Omarchy bar button that controls a separate Qt app. A normal QuickShell popup is the wrong fit for the reader because it dismisses on outside clicks. Hosting the full reader in QuickShell would avoid a separate process, but would move playback and draft handling into the shell and offer less reuse on Windows and Android.

## Behavior and constraints

- A left click on the QQprompter widget shows the reader or starts it if needed. A second click hides and pauses it. Showing it again restores the current position in the same session, paused. Clicking outside never dismisses playback.
- Keep the app launcher entry as a fallback. It shows the existing window instead of toggling it. There is at most one reader instance; the bar uses a local toggle command, with no network connection. If the strip covers the icon, the strip's existing Close button remains available.
- Hiding from the bar preserves unfinished editor text without forcing a save. Existing saved drafts, speed and width remain available after the rename; keep the internal storage path stable. Match the other Omarchy bar widgets for icon styling and tooltip behavior.
- Verify on the real bar: show, hide, restore paused at the same spot, switch apps while scrolling, reopen via the launcher without duplicates, and keep the saved draft across restart.

## Later releases

Windows comes next as a standalone always-on-top reader, then Android as an APK. Both should reuse the Qt reading UI and playback where practical; platform-specific windowing stays separate. Android floating over other apps is a separate design decision because it requires special permission and can be blocked on some screens. Neither port nor cross-device sync is part of this bar-button change.
