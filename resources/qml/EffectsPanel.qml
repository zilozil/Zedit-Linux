import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import "."

Rectangle {
    id: root
    color: Theme.panel
    clip: true

    property int layerId: -1
    property var jobs: []

    function refresh() { effectsModel = layerId >= 0 ? App.layerEffects(App.currentCompId, layerId) : [] }
    property var effectsModel: []
    property bool hasSelection: layerId >= 0 && App.layerProps(App.currentCompId, layerId).name !== undefined

    onLayerIdChanged: refresh()
    Connections {
        target: App
        function onTimelineChanged() { root.refresh() }
        function onCurrentCompChanged() { root.refresh() }
    }

    ScrollView {
        anchors.fill: parent
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        Column {
            width: root.width - 20
            x: 10
            spacing: 8

            Row {
                spacing: 6
                width: parent.width
                ComboBox {
                    id: catalog
                    width: parent.width - addButton.width - 12
                    model: {
                        var list = []
                        var cat = App.effectCatalog()
                        for (var i = 0; i < cat.length; ++i) list.push(cat[i])
                        return list
                    }
                    Accessible.name: "Effect catalog"
                }
                Button {
                    id: addButton
                    text: "Add"
                    enabled: root.hasSelection && catalog.currentIndex >= 0 && catalog.count > 0
                    onClicked: {
                        var cat = App.effectCatalog()
                        App.addEffect(App.currentCompId, root.layerId, cat[catalog.currentIndex].id)
                    }
                    Accessible.name: "Add effect"
                }
            }

            Repeater {
                model: root.effectsModel.length
                delegate: Column {
                    id: fxItem
                    width: parent.width
                    spacing: 4
                    property var fx: root.effectsModel[index]
                    property int fxIndex: index

                    Rectangle {
                        width: parent.width
                        height: 28
                        color: Theme.panelAlt
                        radius: 3
                        Row {
                            anchors.verticalCenter: parent.verticalCenter
                            leftPadding: 6
                            spacing: 4
                            Label { color: Theme.text; width: parent.parent.width - 110; elide: Text.ElideRight; text: fx.name !== undefined ? fx.name : fx.id }
                            AbstractButton {
                                contentItem: Text { text: "\\u2191"; color: Theme.text }
                                onClicked: App.moveEffect(App.currentCompId, root.layerId, index, index - 1)
                                Accessible.name: "Move effect up"
                            }
                            AbstractButton {
                                contentItem: Text { text: "\\u2193"; color: Theme.text }
                                onClicked: App.moveEffect(App.currentCompId, root.layerId, index, index + 1)
                                Accessible.name: "Move effect down"
                            }
                            AbstractButton {
                                contentItem: Text { text: "\\u2715"; color: Theme.playhead }
                                onClicked: App.removeEffect(App.currentCompId, root.layerId, index)
                                Accessible.name: "Remove effect"
                            }
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: 2
                        Repeater {
                            model: fx.params !== undefined ? fx.params.length : 0
                            delegate: Row {
                                width: parent.width
                                spacing: 6
                                property var pm: fx.params[index]
                                Label {
                                    width: 90
                                    color: Theme.dimText
                                    text: pm.name !== undefined ? pm.name : pm.id
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Slider {
                                    id: pslider
                                    width: parent.width - 130
                                    from: pm.min !== undefined ? pm.min : 0
                                    to: pm.max !== undefined ? pm.max : 100
                                    value: Number(pm.value)
                                    stepSize: 0.01
                                    onMoved: App.setEffectParam(App.currentCompId, root.layerId, fxItem.fxIndex, pm.id, value, false)
                                    Accessible.name: pm.name !== undefined ? pm.name : pm.id
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                AbstractButton {
                                    width: 24
                                    height: 24
                                    contentItem: Text {
                                        text: pm.k ? "\\u25c6" : "\\u25c7"
                                        color: pm.k ? Theme.keyframe : Theme.dimText
                                        font.pixelSize: 14
                                    }
                                    onClicked: App.toggleEffectKeyframe(App.currentCompId, root.layerId, fxItem.fxIndex, pm.id, pslider.value)
                                    ToolTip.visible: hovered
                                    ToolTip.text: "Toggle keyframe"
                                    Accessible.name: "Toggle keyframe for " + pm.id
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                        Row {
                            spacing: 6
                            Button {
                                text: "Save preset"
                                enabled: root.hasSelection
                                onClicked: presetSaveDialog.open()
                                Accessible.name: "Save effect preset"
                            }
                            Button {
                                text: "Load preset"
                                enabled: root.hasSelection
                                onClicked: presetLoadDialog.open()
                                Accessible.name: "Load effect preset"
                            }
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: presetSaveDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["Zedit effect preset (*.zeditfx)"]
        onAccepted: App.saveEffectPreset(selectedFile.toString().replace("file://", ""), App.currentCompId, root.layerId)
    }
    FileDialog {
        id: presetLoadDialog
        fileMode: FileDialog.OpenFile
        nameFilters: ["Zedit effect preset (*.zeditfx)"]
        onAccepted: App.loadEffectPreset(selectedFile.toString().replace("file://", ""), App.currentCompId, root.layerId)
    }
}
