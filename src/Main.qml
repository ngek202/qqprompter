import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: Math.min(620, Screen.width || 620)
    height: Math.min(backend.editing ? 380 : 2 * scriptView.lineHeight + 9
                     + controls.Layout.preferredHeight
                     + (saveNotice.visible ? Math.ceil(saveNotice.implicitHeight) : 0), Screen.height || 380)
    flags: Qt.FramelessWindowHint
    title: "QQprompter"
    onVisibleChanged: if (!visible) backend.pause()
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

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: backend.editing ? 12 : 4
            Layout.leftMargin: 16
            Layout.rightMargin: 16

            Item {
                id: viewport
                objectName: "readingViewport"
                width: parent.width
                height: Math.min(parent.height, 2 * scriptView.lineHeight)
                visible: !backend.editing
                clip: true

                FontMetrics { id: readingMetrics; font: scriptView.font }

                Text {
                    id: scriptView
                    objectName: "readingScript"
                    width: Math.min(parent.width, backend.readingWidth)
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: -backend.position
                    text: backend.script
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignLeft
                    lineHeightMode: Text.FixedHeight
                    lineHeight: Math.ceil(readingMetrics.lineSpacing * 1.15)
                    color: theme.foreground
                    font.pixelSize: 28
                    visible: backend.script.trim().length > 0
                    readonly property real endPosition: backend.script.trim().length > 0
                        ? Math.max(8, implicitHeight - lineHeight) : 0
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
            id: saveNotice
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
            id: controls
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(48, Math.ceil(implicitHeight))
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            spacing: 4

            Label {
                visible: backend.editing
                Layout.leftMargin: 6
                text: qsTr("Reading width")
                font.weight: Font.Medium
            }
            Slider {
                id: widthSlider
                objectName: "readingWidthSlider"
                visible: backend.editing
                Layout.preferredWidth: 132
                Layout.minimumWidth: 60
                Accessible.name: qsTr("Reading width")
                from: 220
                to: 420
                stepSize: 10
                snapMode: Slider.SnapAlways
                value: backend.readingWidth
                onMoved: if (!pressed) backend.setReadingWidth(value)
                onPressedChanged: if (!pressed) backend.setReadingWidth(value)
            }
            Label {
                visible: backend.editing
                text: qsTr("%1 px").arg(widthSlider.value)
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
            Item {
                id: handle
                objectName: "dragHandle"
                Layout.fillWidth: true
                Layout.minimumWidth: 36
                Layout.preferredHeight: 38

                Rectangle {
                    anchors.centerIn: parent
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
                objectName: "closeButton"
                text: qsTr("Close")
                flat: true
                onClicked: win.close()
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
