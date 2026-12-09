import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import "."

Rectangle {
    id: root
    color: Theme.panel
    clip: true

    property int selectedLayer: -1

    function openProject() { openDialog.open() }

    function duplicateSelected() {
        var row = App.layers(App.currentCompId)[selectedLayer]
        if (row) App.duplicateLayers(App.currentCompId, [row.id])
    }

    function deleteSelected() {
        var row = App.layers(App.currentCompId)[selectedLayer]
        if (row) App.removeLayers(App.currentCompId, [row.id], false)
    }

    Column {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Label { color: Theme.dimText; font.bold: true; text: "Compositions" }

        ListView {
            id: compList
            width: parent.width
            height: Math.min(120, contentHeight)
            model: App.compositions()
            delegate: ItemDelegate {
                width: compList.width
                contentItem: Label { color: Theme.text; text: modelData.name !== undefined ? modelData.name : modelData }
                highlighted: modelData.id !== undefined && modelData.id === App.currentCompId
                onClicked: {
                    if (modelData.id !== undefined) App.currentCompId = modelData.id
                }
                Accessible.name: "Composition " + (modelData.name !== undefined ? modelData.name : modelData)
            }
        }

        Row {
            spacing: 6
            Button {
                text: "New comp"
                onClicked: App.addComposition("Composition " + (compList.count + 1), 1920, 1080, 30, 300)
                Accessible.name: "New composition"
            }
            Button {
                text: "Open\u2026"
                onClicked: openDialog.open()
                Accessible.name: "Open project"
            }
            Button {
                text: "Save"
                onClicked: App.saveProject()
                Accessible.name: "Save project"
            }
        }

        Label { color: Theme.dimText; font.bold: true; text: "Media bin" }

        ListView {
            id: mediaList
            width: parent.width
            height: Math.max(80, parent.height - 260)
            model: App.mediaBin()
            delegate: ItemDelegate {
                width: mediaList.width
                contentItem: Column {
                    Label { color: Theme.text; text: modelData.name !== undefined ? modelData.name : modelData; elide: Text.ElideRight; width: mediaList.width - 20 }
                    Label {
                        color: Theme.dimText
                        font.pixelSize: 10
                        text: (modelData.type !== undefined ? modelData.type : "") +
                            (modelData.duration !== undefined && modelData.duration > 0 ? "  " + modelData.duration.toFixed(1) + "s" : "")
                    }
                }
                onDoubleClicked: {
                    var name = modelData.name !== undefined ? modelData.name : modelData
                    App.addMediaLayer(App.currentCompId, name)
                }
                Accessible.name: "Media " + (modelData.name !== undefined ? modelData.name : modelData) + ", double-click to add"
            }
        }

        Row {
            spacing: 6
            Button {
                text: "Import media\u2026"
                onClicked: importDialog.open()
                Accessible.name: "Import media"
            }
        }

        Label { color: Theme.dimText; font.bold: true; text: "Add layer" }

        Flow {
            width: parent.width
            spacing: 4
            Repeater {
                model: App.layerTypes()
                delegate: Button {
                    text: modelData
                    onClicked: App.addLayer(App.currentCompId, modelData)
                    Accessible.name: "Add " + modelData + " layer"
                }
            }
        }

        Row {
            spacing: 6
            Button {
                text: "Delete layer"
                enabled: selectedLayer >= 0
                onClicked: {
                    var row = App.layers(App.currentCompId)[selectedLayer]
                    if (row) App.removeLayers(App.currentCompId, [row.id], false)
                }
                Accessible.name: "Delete selected layer"
            }
            Button {
                text: "Duplicate"
                enabled: selectedLayer >= 0
                onClicked: {
                    var row = App.layers(App.currentCompId)[selectedLayer]
                    if (row) App.duplicateLayers(App.currentCompId, [row.id])
                }
                Accessible.name: "Duplicate selected layer"
            }
        }
    }

    FileDialog {
        id: importDialog
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Media files (*.mp4 *.mov *.mkv *.webm *.png *.jpg *.jpeg *.webp *.gif *.svg *.wav *.mp3 *.aac *.ogg *.flac)", "All files (*)"]
        onAccepted: App.importMedia(selectedFiles)
    }
    FileDialog {
        id: openDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["Zedit project (*.zedit *.json)"]
        onAccepted: App.openProject(selectedFile.toString().replace("file://", ""))
    }
}
