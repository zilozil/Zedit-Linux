import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "."

ApplicationWindow {
    id: window
    width: 1500
    height: 940
    visible: true
    title: "Zedit — " + App.projectName + (App.dirty ? " *" : "")
    color: Theme.bg

    property int selectedLayerId: -1

    menuBar: MenuBar {
        Menu {
            title: "&File"
            Action { text: "New"; shortcut: App.shortcuts().newProject; onTriggered: App.newProject("Untitled Project", 1920, 1080, 30, 300) }
            Action { text: "Open\u2026"; shortcut: App.shortcuts().open; onTriggered: bin.openProject() }
            Action { text: "Save"; shortcut: App.shortcuts().save; onTriggered: App.saveProject() }
            MenuSeparator { }
            Action { text: "Render\u2026"; onTriggered: renderDialog.open() }
            MenuSeparator { }
            Action { text: "Quit"; shortcut: "Ctrl+Q"; onTriggered: Qt.quit() }
        }
        Menu {
            title: "&Edit"
            Action { text: "Undo"; shortcut: App.shortcuts().undo; onTriggered: App.undo() }
            Action { text: "Redo"; shortcut: App.shortcuts().redo; onTriggered: App.redo() }
            MenuSeparator { }
            Action { text: "Duplicate layer"; shortcut: App.shortcuts().duplicate; onTriggered: bin.duplicateSelected() }
            Action { text: "Delete layer"; shortcut: App.shortcuts().deleteSelection; onTriggered: bin.deleteSelected() }
            Action { text: "Split at playhead"; shortcut: App.shortcuts().split; onTriggered: App.splitLayersAt(App.currentCompId, selectedIds(), App.currentFrame) }
            MenuSeparator { }
            Action { text: "Add marker"; shortcut: App.shortcuts().addMarker; onTriggered: App.addMarker(App.currentCompId, App.currentFrame, "Marker") }
            Action { text: "Shortcuts\u2026"; onTriggered: shortcutsDialog.open() }
        }
        Menu {
            title: "&Layer"
            Menu {
                title: "Add"
                Instantiator {
                    model: App.layerTypes()
                    delegate: Action { text: modelData; onTriggered: App.addLayer(App.currentCompId, modelData) }
                    onObjectAdded: (i, o) => addMenu.insertAction(-1, o)
                    onObjectRemoved: (i, o) => addMenu.removeAction(o)
                }
                id: addMenu
            }
        }
        Menu {
            title: "&View"
            Action { text: "Play / pause"; shortcut: App.shortcuts().playPause; onTriggered: App.togglePlay() }
            Action { text: "Next frame"; shortcut: App.shortcuts().nextFrame; onTriggered: App.currentFrame = App.currentFrame + 1 }
            Action { text: "Previous frame"; shortcut: App.shortcuts().prevFrame; onTriggered: App.currentFrame = Math.max(0, App.currentFrame - 1) }
            MenuSeparator { }
            Action { text: "Grid"; checkable: true; checked: App.gridVisible; onTriggered: App.gridVisible = !App.gridVisible }
            Action { text: "Safe areas"; checkable: true; checked: App.safeAreaVisible; onTriggered: App.safeAreaVisible = !App.safeAreaVisible }
            Action { text: "Symmetry"; checkable: true; checked: App.symmetryVisible; onTriggered: App.symmetryVisible = !App.symmetryVisible }
            MenuSeparator { }
            Menu {
                title: "Preview scale"
                Action { text: "100%"; checkable: true; checked: App.previewScale === 1.0; onTriggered: App.previewScale = 1.0 }
                Action { text: "50%"; checkable: true; checked: App.previewScale === 0.5; onTriggered: App.previewScale = 0.5 }
                Action { text: "25%"; checkable: true; checked: App.previewScale === 0.25; onTriggered: App.previewScale = 0.25 }
            }
            MenuSeparator { }
            Menu {
                title: "Theme"
                Action { text: "Dark"; checkable: true; checked: !Theme.light && !Theme.highContrast; onTriggered: { Theme.light = false; Theme.highContrast = false; App.theme = "dark" } }
                Action { text: "Light"; checkable: true; checked: Theme.light; onTriggered: { Theme.light = true; Theme.highContrast = false; App.theme = "light" } }
                Action { text: "High contrast"; checkable: true; checked: Theme.highContrast; onTriggered: { Theme.highContrast = true; App.theme = Theme.light ? "light-hc" : "dark-hc" } }
            }
        }
        Menu {
            title: "&Help"
            Action { text: "Shortcuts\u2026"; onTriggered: shortcutsDialog.open() }
        }
    }

    function selectedIds() {
        var row = App.layers(App.currentCompId)[timeline.selectedLayer]
        return row ? [row.id] : []
    }

    SplitView {
        anchors.fill: parent
        orientation: Qt.Vertical

        SplitView {
            SplitView.fillWidth: true
            SplitView.fillHeight: true
            orientation: Qt.Horizontal

            ProjectBin {
                id: bin
                SplitView.preferredWidth: 260
                SplitView.minimumWidth: 180
                selectedLayer: timeline.selectedLayer
            }

            Viewer {
                id: viewer
                SplitView.fillWidth: true
                compW: {
                    var info = App.compositionInfo(App.currentCompId)
                    return info.width !== undefined ? info.width : 1920
                }
                compH: {
                    var info = App.compositionInfo(App.currentCompId)
                    return info.height !== undefined ? info.height : 1080
                }
            }

            SplitView {
                SplitView.preferredWidth: 340
                SplitView.minimumWidth: 260
                orientation: Qt.Vertical

                TabBar {
                    id: rightTabs
                    TabButton { text: "Properties" }
                    TabButton { text: "Effects" }
                }
                StackLayout {
                    SplitView.fillWidth: true
                    SplitView.fillHeight: true
                    currentIndex: rightTabs.currentIndex
                    PropertiesPanel { layerId: window.selectedLayerId }
                    EffectsPanel { layerId: window.selectedLayerId }
                }
            }
        }

        Column {
            SplitView.preferredHeight: 260
            SplitView.minimumHeight: 140
            width: parent.width

            Row {
                width: parent.width
                height: 34
                spacing: 6
                leftPadding: 6
                Button { text: "Split"; onClicked: App.splitLayersAt(App.currentCompId, window.selectedIds(), App.currentFrame); Accessible.name: "Split layer at playhead" }
                Button { text: "Duplicate"; onClicked: bin.duplicateSelected(); Accessible.name: "Duplicate layer" }
                Button { text: "Delete"; onClicked: bin.deleteSelected(); Accessible.name: "Delete layer" }
                Button { text: "Undo"; onClicked: App.undo(); Accessible.name: "Undo" }
                Button { text: "Redo"; onClicked: App.redo(); Accessible.name: "Redo" }
            }

            Timeline {
                id: timeline
                width: parent.width
                height: parent.height - 34
            }
        }
    }

    function selectLayer(index) {
        timeline.selectedLayer = index
        var row = App.layers(App.currentCompId)[index]
        selectedLayerId = row ? row.id : -1
    }

    RenderDialog { id: renderDialog }
    ShortcutsDialog { id: shortcutsDialog }

    Dialog {
        id: recoveryDialog
        modal: true
        title: "Recover unsaved work?"
        parent: Overlay.overlay
        anchors.centerIn: parent
        standardButtons: Dialog.Yes | Dialog.No
        property string recoveryPath: ""
        Label {
            color: Theme.text
            text: "An autosave from a previous session was found:\n" + recoveryDialog.recoveryPath + "\nRestore it?"
            Accessible.name: "Crash recovery prompt"
        }
        onAccepted: App.loadRecovery(recoveryDialog.recoveryPath)
    }

    Component.onCompleted: {
        var candidates = App.recoveryCandidates()
        if (candidates.length > 0) {
            recoveryDialog.recoveryPath = candidates[candidates.length - 1]
            recoveryDialog.open()
        }
    }

    Connections {
        target: App
        function onCurrentCompChanged() { window.selectLayer(-1) }
    }

    Connections {
        target: timeline
        function onSelectedLayerChanged() { window.selectLayer(timeline.selectedLayer) }
    }

    Connections {
        target: App
        function onFrameAvailable(version) { viewer.frameVersion = version }
    }
}
