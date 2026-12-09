import QtQuick
import QtQuick.Controls
import "."

Rectangle {
    id: root
    color: Theme.bg
    clip: true

    property real zoom: 1.0
    property point pan: Qt.point(0, 0)
    property int frameVersion: -1
    property int compW: 1920
    property int compH: 1080

    function fit() {
        zoom = Math.min(width / Math.max(compW, 1), height / Math.max(compH, 1)) * 0.92
        pan = Qt.point(0, 0)
    }

    onWidthChanged: if (frameVersion < 0) fit()
    Component.onCompleted: fit()

    Image {
        id: frameImage
        source: "image://frames/view?v=" + frameVersion
        cache: false
        smooth: true
        mipmap: false
        fillMode: Image.PreserveAspectFit
        width: root.compW * root.zoom
        height: root.compH * root.zoom
        x: (root.width - width) / 2 + root.pan.x
        y: (root.height - height) / 2 + root.pan.y
        asynchronous: false
    }

    Canvas {
        id: overlays
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var imgX = frameImage.x, imgY = frameImage.y
            var imgW = frameImage.width, imgH = frameImage.height
            if (App.gridVisible) {
                ctx.strokeStyle = "rgba(255,255,255,0.25)"
                ctx.lineWidth = 1
                for (var i = 1; i < 3; ++i) {
                    ctx.beginPath()
                    ctx.moveTo(imgX + imgW * i / 3, imgY)
                    ctx.lineTo(imgX + imgW * i / 3, imgY + imgH)
                    ctx.stroke()
                    ctx.beginPath()
                    ctx.moveTo(imgX, imgY + imgH * i / 3)
                    ctx.lineTo(imgX + imgW, imgY + imgH * i / 3)
                    ctx.stroke()
                }
            }
            if (App.safeAreaVisible) {
                ctx.strokeStyle = "rgba(255,220,80,0.7)"
                ctx.lineWidth = 1
                ctx.strokeRect(imgX + imgW * 0.05, imgY + imgH * 0.05, imgW * 0.9, imgH * 0.9)
                ctx.strokeStyle = "rgba(255,160,60,0.7)"
                ctx.strokeRect(imgX + imgW * 0.1, imgY + imgH * 0.1, imgW * 0.8, imgH * 0.8)
            }
            if (App.symmetryVisible) {
                ctx.strokeStyle = "rgba(120,200,255,0.6)"
                ctx.beginPath()
                ctx.moveTo(imgX + imgW / 2, imgY)
                ctx.lineTo(imgX + imgW / 2, imgY + imgH)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(imgX, imgY + imgH / 2)
                ctx.lineTo(imgX + imgW, imgY + imgH / 2)
                ctx.stroke()
            }
        }
        Connections {
            target: App
            function onOverlaysChanged() { overlays.requestPaint() }
            function onFrameAvailable(v) { overlays.requestPaint() }
        }
    }

    WheelHandler {
        acceptedModifiers: Qt.NoModifier
        onWheel: (event) => {
            if (event.angleDelta.y > 0) root.zoom = Math.min(root.zoom * 1.15, 16)
            else root.zoom = Math.max(root.zoom / 1.15, 0.05)
        }
    }

    PinchHandler {
        onActiveScaleChanged: root.zoom = Math.max(0.05, Math.min(16, root.zoom * activeScale / (activeScale > 1 ? 1.001 : 0.999)))
        onActiveTranslationChanged: (t) => { root.pan.x += t.x * 0.5; root.pan.y += t.y * 0.5 }
    }

    DragHandler {
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        target: null
        onTranslationChanged: (t) => { root.pan.x += t.x; root.pan.y += t.y }
    }

    Label {
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 8
        color: Theme.dimText
        text: Math.round(root.zoom * 100) + "%  " + root.compW + "×" + root.compH
    }

    Row {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 6
        spacing: 6
        AbstractButton {
            contentItem: Text { text: "Fit"; color: Theme.text }
            background: Rectangle { color: Theme.panel; border.color: Theme.border; radius: 3 }
            onClicked: root.fit()
            Accessible.name: "Fit view"
        }
        AbstractButton {
            contentItem: Text { text: "1:1"; color: Theme.text }
            background: Rectangle { color: Theme.panel; border.color: Theme.border; radius: 3 }
            onClicked: { root.zoom = 1.0; root.pan = Qt.point(0, 0) }
            Accessible.name: "Actual size"
        }
    }
}
