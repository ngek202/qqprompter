import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: Math.min(620, Screen.width || 620)
    height: Math.min(backend.editing ? 380 : 194, Screen.height || 380)
    flags: Qt.FramelessWindowHint
    title: qsTr("Teleprompter")
    color: theme.background
    property var placement: null
    property bool closeWithoutSaving: false
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    function readScript() {
        backend.finishEdit(editor.text === editor.initialText ? backend.script : editor.text)
    }

    onClosing: event => {
        const dirty = backend.editing && editor.text !== editor.initialText
        if (dirty && !closeWithoutSaving) {
            readScript()
            if (backend.unsaved) {
                event.accepted = false
                backend.edit()
                closeDialog.open()
            }
        } else if (!closeWithoutSaving && backend.unsaved) {
            event.accepted = false
            closeDialog.open()
        }
    }

    Shortcut { sequence: "Ctrl+Return"; enabled: backend.editing; onActivated: win.readScript() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }

    Connections {
        target: backend
        function onEditingChanged() {
            win.placement?.setEditing(backend.editing)
            if (backend.editing)
                editor.loadScript()
        }
    }

    FrameAnimation {
        running: backend.playing
        onTriggered: backend.advance(frameTime)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 8
            spacing: 0

            Item {
                id: handle
                objectName: "dragHandle"
                Layout.fillWidth: true
                Layout.preferredHeight: 30

                Rectangle {
                    anchors.centerIn: parent
                    // The grip itself stays aligned with the center of the reading surface.
                    anchors.horizontalCenterOffset: (closeButton.width - 4) / 2
                    width: 30
                    height: 3
                    radius: 1.5
                    color: theme.foreground
                    opacity: drag.containsMouse ? 0.85 : 0.45
                }
                MouseArea {
                    id: drag
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    preventStealing: true
                    onPressed: mouse => win.placement?.beginDrag(handle.mapToItem(win.contentItem, mouse.x, mouse.y))
                    onPositionChanged: win.placement?.dragTo()
                    onReleased: win.placement?.endDrag()
                    onCanceled: win.placement?.cancelDrag()
                }
                ToolTip.visible: drag.containsMouse && !drag.pressed
                ToolTip.delay: 850
                ToolTip.text: qsTr("Drag to move")
            }

            Button {
                id: closeButton
                objectName: "closeButton"
                text: qsTr("Close")
                flat: true
                Layout.preferredHeight: 32
                onClicked: win.close()
            }
        }

        Item {
            id: panel
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16

            Item {
                anchors.fill: parent
                visible: !backend.editing
                clip: true

                Text {
                    id: scriptView
                    objectName: "readingScript"
                    width: parent.width - 12
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 8 - backend.position
                    text: backend.script
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignLeft
                    lineHeight: 1.22
                    color: theme.foreground
                    font.pixelSize: 28
                    visible: backend.script.trim().length > 0
                    readonly property real endPosition: Math.max(8, implicitHeight - font.pixelSize * 1.25)
                    onEndPositionChanged: backend.setEndPosition(endPosition)
                    Component.onCompleted: backend.setEndPosition(endPosition)
                }

                Label {
                    anchors.centerIn: parent
                    visible: !scriptView.visible && parent.visible
                    text: qsTr("Add a script to start reading.")
                    color: theme.foreground
                }
            }

            ScrollView {
                anchors.fill: parent
                visible: backend.editing
                contentWidth: availableWidth
                clip: true

                TextArea {
                    id: editor
                    objectName: "scriptEditor"
                    property string initialText
                    placeholderText: qsTr("Paste or type your script here…")
                    Accessible.name: qsTr("Script")
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    padding: 12
                    font.pixelSize: 17
                    Material.roundedScale: theme.radius

                    function loadScript() {
                        text = backend.script
                        initialText = text
                        forceActiveFocus()
                    }
                    Component.onCompleted: {
                        if (backend.editing)
                            loadScript()
                    }
                }
            }
        }

        Label {
            visible: backend.saveError.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            color: theme.foreground
            wrapMode: Text.Wrap
            text: backend.saveError
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.preferredHeight: 1
            color: theme.foreground
            opacity: 0.18
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            spacing: 4

            Label {
                visible: backend.editing
                Layout.fillWidth: true
                Layout.leftMargin: 6
                text: qsTr("Script")
                font.weight: Font.Medium
            }
            Button {
                id: readButton
                objectName: "readButton"
                visible: backend.editing
                text: qsTr("Read")
                highlighted: true
                Material.roundedScale: theme.radius
                contentItem: Label {
                    text: readButton.text
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: win.readScript()
            }
            Button {
                id: playButton
                objectName: "playButton"
                visible: !backend.editing
                enabled: backend.canPlay
                text: backend.playing ? qsTr("Pause") : qsTr("Play")
                highlighted: true
                Material.roundedScale: theme.radius
                contentItem: Label {
                    text: playButton.text
                    color: theme.accentForeground
                    opacity: playButton.enabled ? 1 : 0.5
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: backend.togglePlayback()
            }
            Button {
                visible: !backend.editing
                enabled: backend.canPlay
                text: qsTr("Restart")
                flat: true
                onClicked: backend.restart()
            }
            Item { visible: !backend.editing; Layout.fillWidth: true }
            ToolButton {
                visible: !backend.editing
                text: "−"
                Accessible.name: qsTr("Slower")
                enabled: backend.speed > 10
                onClicked: backend.setSpeed(backend.speed - 5)
            }
            Label {
                visible: !backend.editing
                text: qsTr("%1 px/s").arg(backend.speed.toLocaleString(Qt.locale(), 'f', 0))
                color: theme.foreground
            }
            ToolButton {
                objectName: "speedUp"
                visible: !backend.editing
                text: "+"
                Accessible.name: qsTr("Faster")
                enabled: backend.speed < 160
                onClicked: backend.setSpeed(backend.speed + 5)
            }
            Button {
                objectName: "editButton"
                visible: !backend.editing
                text: qsTr("Edit")
                flat: true
                onClicked: backend.edit()
            }
        }
    }

    Dialog {
        id: closeDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Close without saving?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: {
            win.closeWithoutSaving = true
            win.close()
        }
    }
}
