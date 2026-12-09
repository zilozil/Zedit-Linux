import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "."

Rectangle {
    id: root
    color: Theme.panel
    clip: true

    property int layerId: -1
    property var props: ({})

    function refresh() {
        props = layerId >= 0 ? App.layerProps(App.currentCompId, layerId) : {}
        textModel = layerId >= 0 && props.type === "text" ? App.textStyle(App.currentCompId, layerId) : {}
        shapeModel = layerId >= 0 && props.type === "shape" ? App.shapeData(App.currentCompId, layerId) : {}
        audioModel = layerId >= 0 ? App.audioProps(App.currentCompId, layerId) : {}
    }
    property var textModel: ({})
    property var shapeModel: ({})
    property var audioModel: ({})

    onLayerIdChanged: refresh()
    Connections {
        target: App
        function onTimelineChanged() { root.refresh() }
        function onCurrentCompChanged() { root.refresh() }
    }

    function numField(prop, value) {
        App.setProp(App.currentCompId, root.layerId, prop, Number(value), false)
    }

    ScrollView {
        anchors.fill: parent
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        Column {
            width: root.width - 20
            x: 10
            spacing: 6

            Label {
                color: Theme.text
                font.bold: true
                text: root.props.name !== undefined ? root.props.name : "No layer selected"
            }

            Repeater {
                model: ["position", "scale", "rotation", "anchor", "opacity", "skew"]
                delegate: TransformRow { }
            }

            GroupBox {
                title: "Layer"
                visible: root.props.name !== undefined
                width: parent.width
                background: Rectangle { color: Theme.panelAlt; border.color: Theme.border; radius: 4 }
                label: Label { color: Theme.dimText; text: parent.title }
                GridLayout {
                    columns: 2
                    width: parent.width
                    Label { color: Theme.dimText; text: "Blend" }
                    ComboBox {
                        Layout.fillWidth: true
                        textRole: "text"
                        model: ListModel {
                            ListElement { text: "Normal"; v: "normal" }
                            ListElement { text: "Add"; v: "add" }
                            ListElement { text: "Multiply"; v: "multiply" }
                            ListElement { text: "Screen"; v: "screen" }
                            ListElement { text: "Overlay"; v: "overlay" }
                            ListElement { text: "Darken"; v: "darken" }
                            ListElement { text: "Lighten"; v: "lighten" }
                            ListElement { text: "Color Dodge"; v: "color-dodge" }
                            ListElement { text: "Color Burn"; v: "color-burn" }
                            ListElement { text: "Hard Light"; v: "hard-light" }
                            ListElement { text: "Soft Light"; v: "soft-light" }
                            ListElement { text: "Difference"; v: "difference" }
                            ListElement { text: "Exclusion"; v: "exclusion" }
                            ListElement { text: "Hue"; v: "hue" }
                            ListElement { text: "Saturation"; v: "saturation" }
                            ListElement { text: "Color"; v: "color" }
                            ListElement { text: "Luminosity"; v: "luminosity" }
                        }
                        currentIndex: {
                            for (var i = 0; i < count; ++i)
                                if (model.get(i).v === root.props.blend) return i
                            return 0
                        }
                        onActivated: (i) => App.setLayerBlend(App.currentCompId, root.layerId, model.get(i).v)
                        Accessible.name: "Blend mode"
                    }
                    Label { color: Theme.dimText; text: "Track matte" }
                    ComboBox {
                        Layout.fillWidth: true
                        textRole: "text"
                        model: ListModel {
                            ListElement { text: "None"; v: "none" }
                            ListElement { text: "Alpha Matte"; v: "alpha" }
                            ListElement { text: "Alpha Inverted"; v: "alpha-inverted" }
                            ListElement { text: "Luma Matte"; v: "luma" }
                            ListElement { text: "Luma Inverted"; v: "luma-inverted" }
                        }
                        currentIndex: {
                            for (var i = 0; i < count; ++i)
                                if (model.get(i).v === root.props.matte) return i
                            return 0
                        }
                        onActivated: (i) => App.setLayerMatte(App.currentCompId, root.layerId, model.get(i).v)
                        Accessible.name: "Track matte"
                    }
                    CheckBox {
                        text: "Visible"
                        checked: root.props.visible === true
                        onClicked: App.setLayerFlag(App.currentCompId, root.layerId, "visible", !checked)
                        Accessible.name: "Layer visible"
                    }
                    CheckBox {
                        text: "Solo"
                        checked: root.props.solo === true
                        onClicked: App.setLayerFlag(App.currentCompId, root.layerId, "solo", !checked)
                        Accessible.name: "Layer solo"
                    }
                    Label { color: Theme.dimText; text: "Parent" }
                    ComboBox {
                        Layout.fillWidth: true
                        model: {
                            var list = ["None"]
                            var rows = App.layers(App.currentCompId)
                            for (var i = 0; i < rows.length; ++i)
                                if (rows[i].id !== root.layerId) list.push(String(rows[i].id) + ": " + rows[i].name)
                            return list
                        }
                        currentIndex: {
                            var pid = root.props.parentId
                            if (!pid) return 0
                            var rows = App.layers(App.currentCompId)
                            var n = 1
                            for (var i = 0; i < rows.length; ++i) {
                                if (rows[i].id === root.layerId) continue
                                if (rows[i].id === pid) return n
                                n++
                            }
                            return 0
                        }
                        onActivated: (i) => {
                            if (i === 0) { App.setLayerParent(App.currentCompId, root.layerId, 0); return }
                            var rows = App.layers(App.currentCompId)
                            var n = 1
                            for (var j = 0; j < rows.length; ++j) {
                                if (rows[j].id === root.layerId) continue
                                if (n === i) { App.setLayerParent(App.currentCompId, root.layerId, rows[j].id); return }
                                n++
                            }
                        }
                        Accessible.name: "Layer parent"
                    }
                }
            }

            GroupBox {
                title: "Text"
                width: parent.width
                visible: root.props.type === "text"
                background: Rectangle { color: Theme.panelAlt; border.color: Theme.border; radius: 4 }
                label: Label { color: Theme.dimText; text: parent.title }
                GridLayout {
                    columns: 2
                    width: parent.width
                    Label { color: Theme.dimText; text: "Content" }
                    TextArea {
                        id: textContent
                        Layout.fillWidth: true
                        color: Theme.text
                        wrapMode: TextArea.Wrap
                        text: root.textModel.text !== undefined ? root.textModel.text : ""
                        onEditingFinished: App.setTextStyle(App.currentCompId, root.layerId, { text: text })
                        Accessible.name: "Text content"
                    }
                    Label { color: Theme.dimText; text: "Font" }
                    ComboBox {
                        Layout.fillWidth: true
                        model: App.systemFonts()
                        editable: true
                        editText: root.textModel.fontFamily !== undefined ? root.textModel.fontFamily : ""
                        onActivated: (i) => App.setTextStyle(App.currentCompId, root.layerId, { fontFamily: model[i] })
                        onAccepted: App.setTextStyle(App.currentCompId, root.layerId, { fontFamily: editText })
                        Accessible.name: "Font family"
                    }
                    CheckBox {
                        text: "Bold"
                        checked: root.textModel.bold === true
                        onClicked: App.setTextStyle(App.currentCompId, root.layerId, { bold: !checked })
                    }
                    CheckBox {
                        text: "Italic"
                        checked: root.textModel.italic === true
                        onClicked: App.setTextStyle(App.currentCompId, root.layerId, { italic: !checked })
                    }
                    Label { color: Theme.dimText; text: "Size" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: 4; to: 2000; value: root.textModel.fontSize !== undefined ? root.textModel.fontSize : 64
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { fontSize: value })
                        Accessible.name: "Font size"
                    }
                    Label { color: Theme.dimText; text: "Tracking" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: -200; to: 2000; value: root.textModel.tracking !== undefined ? root.textModel.tracking : 0
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { tracking: value })
                        Accessible.name: "Tracking"
                    }
                    Label { color: Theme.dimText; text: "Line spacing" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: 50; to: 400; value: root.textModel.lineHeight !== undefined ? root.textModel.lineHeight * 100 : 120
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { lineHeight: value / 100 })
                        Accessible.name: "Line spacing"
                    }
                    Label { color: Theme.dimText; text: "Fill" }
                    Row {
                        Layout.fillWidth: true
                        CheckBox {
                            text: "Gradient"
                            checked: root.textModel.gradientFill === true
                            onClicked: App.setTextStyle(App.currentCompId, root.layerId, { gradientFill: !checked })
                        }
                        TextField {
                            text: root.textModel.fillColor !== undefined ? root.textModel.fillColor : "#ffffffff"
                            onEditingFinished: App.setTextStyle(App.currentCompId, root.layerId, { fillColor: text })
                            Accessible.name: "Fill color (hex)"
                        }
                    }
                    Label { color: Theme.dimText; text: "Stroke" }
                    Row {
                        Layout.fillWidth: true
                        TextField {
                            width: 90
                            text: root.textModel.strokeColor !== undefined ? root.textModel.strokeColor : "#ff000000"
                            onEditingFinished: App.setTextStyle(App.currentCompId, root.layerId, { strokeColor: text })
                            Accessible.name: "Stroke color (hex)"
                        }
                        SpinBox {
                            from: 0; to: 100; value: root.textModel.strokeWidth !== undefined ? root.textModel.strokeWidth : 0
                            onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { strokeWidth: value })
                            Accessible.name: "Stroke width"
                        }
                    }
                    CheckBox {
                        text: "Drop shadow"
                        checked: root.textModel.shadow === true
                        onClicked: App.setTextStyle(App.currentCompId, root.layerId, { shadow: !checked })
                        Accessible.name: "Text shadow"
                    }
                    Label { color: Theme.dimText; text: "Shadow blur" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: 0; to: 100; value: root.textModel.shadowBlur !== undefined ? root.textModel.shadowBlur : 4
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { shadowBlur: value })
                        Accessible.name: "Shadow blur"
                    }
                    Label { color: Theme.dimText; text: "Per-char position" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: -2000; to: 2000; value: root.textModel.perCharPosition !== undefined ? root.textModel.perCharPosition : 0
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { perCharPosition: value })
                        Accessible.name: "Per-character position"
                    }
                    Label { color: Theme.dimText; text: "Per-char opacity" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: 0; to: 100; value: root.textModel.perCharOpacity !== undefined ? root.textModel.perCharOpacity : 100
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { perCharOpacity: value })
                        Accessible.name: "Per-character opacity"
                    }
                    Label { color: Theme.dimText; text: "Per-char rotation" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: -180; to: 180; value: root.textModel.perCharRotation !== undefined ? root.textModel.perCharRotation : 0
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { perCharRotation: value })
                        Accessible.name: "Per-character rotation"
                    }
                    Label { color: Theme.dimText; text: "Stagger" }
                    SpinBox {
                        Layout.fillWidth: true
                        from: -200; to: 200; value: root.textModel.stagger !== undefined ? root.textModel.stagger : 0
                        onValueModified: App.setTextStyle(App.currentCompId, root.layerId, { stagger: value })
                        Accessible.name: "Stagger"
                    }
                }
            }

            GroupBox {
                title: "Shape"
                width: parent.width
                visible: root.props.type === "shape"
                background: Rectangle { color: Theme.panelAlt; border.color: Theme.border; radius: 4 }
                label: Label { color: Theme.dimText; text: parent.title }
                GridLayout {
                    columns: 2
                    width: parent.width
                    Label { color: Theme.dimText; text: "Kind" }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["Rectangle", "Ellipse", "Polygon", "Star", "Pen path"]
                        currentIndex: root.shapeModel.kind !== undefined ? root.shapeModel.kind : 0
                        onActivated: (i) => App.setShapeData(App.currentCompId, root.layerId, { kind: i })
                        Accessible.name: "Shape kind"
                    }
                    Label { color: Theme.dimText; text: "Width" }
                    SpinBox { Layout.fillWidth: true; from: 1; to: 8000; value: root.shapeModel.width !== undefined ? root.shapeModel.width : 200
                        onValueModified: App.setShapeData(App.currentCompId, root.layerId, { width: value }) }
                    Label { color: Theme.dimText; text: "Height" }
                    SpinBox { Layout.fillWidth: true; from: 1; to: 8000; value: root.shapeModel.height !== undefined ? root.shapeModel.height : 200
                        onValueModified: App.setShapeData(App.currentCompId, root.layerId, { height: value }) }
                    Label { color: Theme.dimText; text: "Corner radius" }
                    SpinBox { Layout.fillWidth: true; from: 0; to: 2000; value: root.shapeModel.cornerRadius !== undefined ? root.shapeModel.cornerRadius : 0
                        onValueModified: App.setShapeData(App.currentCompId, root.layerId, { cornerRadius: value }) }
                    Label { color: Theme.dimText; text: "Sides" }
                    SpinBox { Layout.fillWidth: true; from: 3; to: 64; value: root.shapeModel.sides !== undefined ? root.shapeModel.sides : 5
                        onValueModified: App.setShapeData(App.currentCompId, root.layerId, { sides: value }) }
                    Label { color: Theme.dimText; text: "Inner radius %" }
                    SpinBox { Layout.fillWidth: true; from: 1; to: 100; value: root.shapeModel.innerRadius !== undefined ? root.shapeModel.innerRadius : 50
                        onValueModified: App.setShapeData(App.currentCompId, root.layerId, { innerRadius: value }) }
                    Label { color: Theme.dimText; text: "Boolean op" }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["None", "Union", "Subtract", "Intersect", "Difference"]
                        currentIndex: root.shapeModel.boolOp !== undefined ? root.shapeModel.boolOp : 0
                        onActivated: (i) => App.setShapeData(App.currentCompId, root.layerId, { boolOp: i })
                        Accessible.name: "Boolean operation"
                    }
                    Label { color: Theme.dimText; text: "Fill" }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["Solid", "Linear gradient", "Radial gradient"]
                        currentIndex: root.shapeModel.fillKind !== undefined ? root.shapeModel.fillKind : 0
                        onActivated: (i) => App.setShapeData(App.currentCompId, root.layerId, { fillKind: i })
                        Accessible.name: "Fill kind"
                    }
                    Label { color: Theme.dimText; text: "Fill color" }
                    TextField {
                        text: root.shapeModel.fillColor !== undefined ? root.shapeModel.fillColor : "#ffffffff"
                        onEditingFinished: App.setShapeData(App.currentCompId, root.layerId, { fillColor: text })
                        Accessible.name: "Fill color (hex)"
                    }
                    Label { color: Theme.dimText; text: "Stroke" }
                    Row {
                        Layout.fillWidth: true
                        TextField {
                            width: 90
                            text: root.shapeModel.strokeColor !== undefined ? root.shapeModel.strokeColor : "#ff000000"
                            onEditingFinished: App.setShapeData(App.currentCompId, root.layerId, { strokeColor: text })
                            Accessible.name: "Shape stroke color (hex)"
                        }
                        SpinBox {
                            from: 0; to: 500; value: root.shapeModel.stroke !== undefined ? root.shapeModel.stroke : 0
                            onValueModified: App.setShapeData(App.currentCompId, root.layerId, { stroke: value })
                            Accessible.name: "Shape stroke width"
                        }
                    }
                    Label { color: Theme.dimText; text: "Pen path" }
                    TextField {
                        Layout.fillWidth: true
                        text: root.shapeModel.penPath !== undefined ? root.shapeModel.penPath : ""
                        placeholderText: "x,y,m; x,y,l; ... (see docs)"
                        onEditingFinished: App.setShapeData(App.currentCompId, root.layerId, { penPath: text })
                        Accessible.name: "Pen path DSL"
                    }
                }
            }

            GroupBox {
                title: "Audio"
                width: parent.width
                visible: root.props.type === "audio" || root.props.type === "video"
                background: Rectangle { color: Theme.panelAlt; border.color: Theme.border; radius: 4 }
                label: Label { color: Theme.dimText; text: parent.title }
                GridLayout {
                    columns: 2
                    width: parent.width
                    Label { color: Theme.dimText; text: "Volume" }
                    Slider {
                        Layout.fillWidth: true
                        from: 0; to: 4; value: root.audioModel.volume !== undefined ? root.audioModel.volume : 1
                        onMoved: App.setAudioProps(App.currentCompId, root.layerId, { volume: value })
                        Accessible.name: "Volume"
                    }
                    Label { color: Theme.dimText; text: "Pan" }
                    Slider {
                        Layout.fillWidth: true
                        from: -1; to: 1; value: root.audioModel.pan !== undefined ? root.audioModel.pan : 0
                        onMoved: App.setAudioProps(App.currentCompId, root.layerId, { pan: value })
                        Accessible.name: "Pan"
                    }
                    Label { color: Theme.dimText; text: "Fade in (s)" }
                    SpinBox { Layout.fillWidth: true; from: 0; to: 60; value: root.audioModel.fadeIn !== undefined ? root.audioModel.fadeIn : 0
                        onValueModified: App.setAudioProps(App.currentCompId, root.layerId, { fadeIn: value }) }
                    Label { color: Theme.dimText; text: "Fade out (s)" }
                    SpinBox { Layout.fillWidth: true; from: 0; to: 60; value: root.audioModel.fadeOut !== undefined ? root.audioModel.fadeOut : 0
                        onValueModified: App.setAudioProps(App.currentCompId, root.layerId, { fadeOut: value }) }
                    CheckBox {
                        text: "Mute"
                        checked: root.audioModel.mute === true
                        onClicked: App.setAudioProps(App.currentCompId, root.layerId, { mute: !checked })
                        Accessible.name: "Mute"
                    }
                }
            }
        }
    }

    component TransformRow: Row {
        required property string modelData
        property string prop: modelData
        property var pv: root.props[prop] !== undefined ? root.props[prop] : {v: 0}
        property bool isPoint: prop === "position" || prop === "scale" || prop === "anchor"
        width: parent ? parent.width : 300
        spacing: 6
        visible: root.props.name !== undefined

        Label {
            width: 76
            color: Theme.text
            text: prop
            anchors.verticalCenter: parent.verticalCenter
        }
        Slider {
            id: slider
            width: parent.width - 120
            from: prop === "opacity" ? 0 : (prop === "scale" ? 1 : -2000)
            to: prop === "opacity" ? 100 : (prop === "scale" ? 800 : 2000)
            stepSize: prop === "rotation" ? 0.1 : 1
            value: typeof pv === "object" && pv !== null && pv.v !== undefined ? Number(pv.v) : 0
            onMoved: {
                if (isPoint)
                    App.setProp(App.currentCompId, root.layerId, prop, Qt.point(value, value), false)
                else
                    App.setProp(App.currentCompId, root.layerId, prop, value, false)
            }
            Accessible.name: prop
            anchors.verticalCenter: parent.verticalCenter
        }
        AbstractButton {
            width: 24
            height: 24
            contentItem: Text {
                text: (typeof pv === "object" && pv !== null && pv.k) ? "\u25c6" : "\u25c7"
                color: (typeof pv === "object" && pv !== null && pv.k) ? Theme.keyframe : Theme.dimText
                font.pixelSize: 16
            }
            onClicked: {
                if (isPoint)
                    App.toggleKeyframe(App.currentCompId, root.layerId, prop, Qt.point(slider.value, slider.value))
                else
                    App.toggleKeyframe(App.currentCompId, root.layerId, prop, slider.value)
            }
            ToolTip.visible: hovered
            ToolTip.text: "Toggle keyframe"
            Accessible.name: "Toggle keyframe for " + prop
            anchors.verticalCenter: parent.verticalCenter
        }
        ComboBox {
            width: 110
            visible: typeof pv === "object" && pv !== null && pv.k === true
            model: App.easingNames()
            onActivated: (i) => App.setKeyframeEasing(App.currentCompId, root.layerId, prop, App.currentFrame, App.easingNames()[i])
            ToolTip.visible: hovered
            ToolTip.text: "Keyframe easing"
            Accessible.name: "Easing for " + prop
            anchors.verticalCenter: parent.verticalCenter
        }
        AbstractButton {
            width: 24
            height: 24
            visible: typeof pv === "object" && pv !== null && pv.k === true
            contentItem: Text { text: "fx"; color: Theme.accent; font.italic: true }
            onClicked: {
                exprInput.text = App.propExpression(App.currentCompId, root.layerId, prop)
                expressionPopup.open()
            }
            ToolTip.visible: hovered
            ToolTip.text: "Edit expression"
            Accessible.name: "Edit expression for " + prop
            anchors.verticalCenter: parent.verticalCenter
        }
        Popup {
            id: expressionPopup
            width: 320
            height: 130
            modal: true
            parent: Overlay.overlay
            anchors.centerIn: parent
            Column {
                spacing: 6
                Label { color: Theme.text; text: "Expression: " + prop }
                TextField {
                    id: exprInput
                    width: 300
                    placeholderText: "e.g. value + comp.frame * 10"
                }
                Row {
                    spacing: 6
                    Button {
                        text: "Apply"
                        onClicked: {
                            App.setPropExpression(App.currentCompId, root.layerId, prop, exprInput.text)
                            expressionPopup.close()
                            root.refresh()
                        }
                    }
                    Button { text: "Close"; onClicked: expressionPopup.close() }
                }
            }
        }
    }
}
