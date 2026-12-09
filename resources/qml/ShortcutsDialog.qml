import QtQuick
import QtQuick.Controls
import "."

Dialog {
    id: root
    title: "Keyboard shortcuts"
    modal: true
    width: 420
    height: 520
    parent: Overlay.overlay
    anchors.centerIn: parent
    standardButtons: Dialog.Close | Dialog.Reset

    onReset: App.resetShortcuts()

    contentItem: Column {
        spacing: 6

        ListView {
            id: list
            width: parent.width
            height: 420
            clip: true
            model: {
                var m = App.shortcuts()
                var keys = []
                for (var k in m) keys.push(k)
                keys.sort()
                return keys
            }
            delegate: Row {
                width: list.width
                spacing: 8
                required property string modelData
                Label {
                    width: 180
                    color: Theme.text
                    text: modelData
                    anchors.verticalCenter: parent.verticalCenter
                }
                TextField {
                    width: 160
                    text: App.shortcuts()[modelData] !== undefined ? App.shortcuts()[modelData] : ""
                    onEditingFinished: App.setShortcut(modelData, text)
                    Accessible.name: "Shortcut for " + modelData
                }
            }
        }

        Label { color: Theme.dimText; text: "Edit a binding and press Enter. Reset restores defaults." }
    }
}
