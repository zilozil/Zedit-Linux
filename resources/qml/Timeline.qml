import QtQuick
import QtQuick.Controls
import "."

Rectangle {
    id: root
    color: Theme.panel
    clip: true

    property string compId: App.currentCompId
    property double fps: 30
    property double duration: 10
    property double pxPerFrame: 6
    property int selectedLayer: -1

    function frameToX(f) { return (f - scrollOffset) * pxPerFrame }
    function xToFrame(x) { return Math.max(0, (x / pxPerFrame) + scrollOffset) }
    property double scrollOffset: 0

    Component.onCompleted: refresh()
    onCompIdChanged: refresh()
    Connections {
        target: App
        function onTimelineChanged() { refresh() }
        function onCurrentCompChanged() { refresh() }
    }

    function refresh() {
        var info = App.compositionInfo(compId)
        fps = info.fps !== undefined ? info.fps : 30
        duration = info.duration !== undefined ? info.duration : 10
        layerModel.clear()
        var rows = App.layers(compId)
        for (var i = 0; i < rows.length; ++i)
            layerModel.append(rows[i])
        markerModel.clear()
        var ms = App.markers(compId)
        for (var j = 0; j < ms.length; ++j)
            markerModel.append(ms[j])
    }

    ListModel { id: layerModel }
    ListModel { id: markerModel }

    Column {
        anchors.fill: parent

        Row {
            width: parent.width
            height: 40

            Rectangle {
                width: 190
                height: parent.height
                color: Theme.panelAlt
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    leftPadding: 6
                    spacing: 4
                    ToolButton {
                        icon.name: ""
                        text: "▶"
                        onClicked: App.togglePlay()
                        ToolTip.visible: hovered
                        ToolTip.text: "Play / Pause (Space)"
                        Accessible.name: "Play or pause"
                    }
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        color: Theme.text
                        text: {
                            var f = Math.floor(App.currentFrame)
                            var s = Math.floor(f / fps)
                            var fr = f - Math.floor(f / fps) * fps
                            return s + ":" + (fr < 10 ? "0" : "") + fr
                        }
                    }
                }
            }

            Rectangle {
                id: ruler
                width: parent.width - 190
                height: parent.height
                color: Theme.panel
                clip: true

                Canvas {
                    id: rulerCanvas
                    anchors.fill: parent
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        ctx.fillStyle = Theme.panel.toString()
                        ctx.fillRect(0, 0, width, height)
                        ctx.strokeStyle = Theme.border.toString()
                        ctx.fillStyle = Theme.dimText.toString()
                        var step = 1
                        while (step * pxPerFrame < 40) step *= fps > 1 ? 2 : 1
                        var first = Math.floor(scrollOffset / step) * step
                        for (var f = first; f < scrollOffset + width / pxPerFrame; f += step) {
                            var x = (f - scrollOffset) * pxPerFrame
                            ctx.beginPath()
                            ctx.moveTo(x, 14)
                            ctx.lineTo(x, height)
                            ctx.stroke()
                            ctx.fillText(String(Math.floor(f / fps)) + "s", x + 3, 12)
                        }
                        for (var m = 0; m < markerModel.count; ++m) {
                            var mx = (markerModel.get(m).frame - scrollOffset) * pxPerFrame
                            ctx.fillStyle = Theme.marker.toString()
                            ctx.beginPath()
                            ctx.moveTo(mx, 14)
                            ctx.lineTo(mx - 5, 6)
                            ctx.lineTo(mx + 5, 6)
                            ctx.closePath()
                            ctx.fill()
                            ctx.fillStyle = Theme.dimText.toString()
                        }
                    }
                    Connections {
                        target: root
                        function onScrollOffsetChanged() { rulerCanvas.requestPaint() }
                        function onPxPerFrameChanged() { rulerCanvas.requestPaint() }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onWheel: (wheel) => {
                        if (wheel.angleDelta.y > 0) pxPerFrame = Math.min(pxPerFrame * 1.25, 60)
                        else pxPerFrame = Math.max(pxPerFrame / 1.25, 0.5)
                    }
                    onPressed: (mouse) => { App.currentFrame = App.snapFrame(compId, xToFrame(mouse.x)) }
                    onPositionChanged: (mouse) => {
                        if (pressed) App.currentFrame = App.snapFrame(compId, xToFrame(mouse.x))
                    }
                }
            }
        }

        Flickable {
            id: flick
            width: parent.width
            height: parent.height - 40
            contentWidth: Math.max(width, (duration + 60) * pxPerFrame)
            contentHeight: layerModel.count * Theme.rowH + 8
            contentX: scrollOffset * pxPerFrame
            onContentXChanged: scrollOffset = contentX / pxPerFrame
            boundsBehavior: Flickable.StopAtBounds

            Column {
                x: 0
                y: 4
                spacing: 0

                Repeater {
                    model: layerModel

                    Item {
                        width: flick.contentWidth
                        height: Theme.rowH

                        Rectangle {
                            width: 190
                            height: Theme.rowH
                            color: selectedLayer === index ? Theme.selection : Theme.panelAlt
                            border.color: Theme.border
                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 8
                                color: Theme.text
                                text: model.name + (model.type !== "Solid" ? "" : "")
                                elide: Text.ElideRight
                                width: 170
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: selectedLayer = index
                            }
                        }

                        Rectangle {
                            x: 190 + model.start * pxPerFrame - scrollOffset * pxPerFrame
                            width: Math.max(8, model.duration * pxPerFrame)
                            height: Theme.rowH - 4
                            y: 2
                            radius: 3
                            color: model.visible ? (selectedLayer === index ? Theme.accent : Theme.accentDim) : "#555a66"
                            opacity: model.type === "Audio" ? 0.75 : 1.0
                            Label {
                                anchors.centerIn: parent
                                color: "#ffffff"
                                font.pixelSize: 11
                                text: model.name
                                elide: Text.ElideRight
                                width: parent.width - 16
                            }

                            MouseArea {
                                id: clipArea
                                anchors.fill: parent
                                cursorShape: Qt.SizeAllCursor
                                property double grabOffset: 0
                                property bool moving: false
                                function frameAt(mx) {
                                    return (mapToItem(flick, mx, 0).x + flick.contentX) / pxPerFrame
                                }
                                onPressed: (mouse) => {
                                    selectedLayer = index
                                    grabOffset = frameAt(mouse.x) - model.start
                                    moving = true
                                }
                                onReleased: moving = false
                                onPositionChanged: (mouse) => {
                                    if (!moving) return
                                    var snapped = App.snapFrame(compId, frameAt(mouse.x) - grabOffset)
                                    App.moveLayers(compId, [model.id], snapped - model.start, 0)
                                }
                            }
                            MouseArea {
                                width: 8
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                cursorShape: Qt.SizeHorCursor
                                property double anchorFrame: 0
                                onPressed: anchorFrame = (mapToItem(flick, mouse.x + width / 2, 0).x + flick.contentX) / pxPerFrame
                                onPositionChanged: (mouse) => {
                                    var f = (mapToItem(flick, mouse.x + width / 2, 0).x + flick.contentX) / pxPerFrame
                                    App.trimLayer(compId, model.id, "out", f - anchorFrame)
                                    anchorFrame = f
                                }
                            }
                            MouseArea {
                                width: 8
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                cursorShape: Qt.SizeHorCursor
                                property double anchorFrame: 0
                                onPressed: anchorFrame = (mapToItem(flick, mouse.x - width / 2, 0).x + flick.contentX) / pxPerFrame
                                onPositionChanged: (mouse) => {
                                    var f = (mapToItem(flick, mouse.x - width / 2, 0).x + flick.contentX) / pxPerFrame
                                    App.trimLayer(compId, model.id, "start", f - anchorFrame)
                                    anchorFrame = f
                                }
                            }
                        }

                        MouseArea {
                            x: 190
                            width: flick.contentWidth
                            height: Theme.rowH
                            onClicked: (mouse) => selectedLayer = index
                        }
                    }
                }
            }

            Rectangle {
                x: 190 + App.currentFrame * pxPerFrame - scrollOffset * pxPerFrame
                y: 0
                width: 1
                height: parent.height
                color: Theme.playhead
                z: 100
            }
        }
    }
}
