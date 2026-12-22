import QtQuick
import qs.Commons as Commons
import qs.Ui as Ui

Ui.BarWidget {
  id: root
  moduleName: "io.github.ngek202.qqprompter"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  Ui.BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: "󰈙"
    tooltipText: strings.t("toggle")
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.LeftButton && root.bar)
        root.bar.run("if command -v teleprompter >/dev/null; then teleprompter --toggle; elif [ -x \"$HOME/.local/bin/teleprompter\" ]; then \"$HOME/.local/bin/teleprompter\" --toggle; else omarchy-notification-send 'QQprompter' 'Install the QQprompter app first.'; fi")
    }
  }
}
