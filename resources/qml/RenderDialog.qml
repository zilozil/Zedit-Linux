import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "."

Dialog {
    id: root
    title: "Render queue"
    modal: true
    width: 460
    height: 560
    parent: Overlay.overlay
    anchors.centerIn: parent

    property string outputPath: ""

    contentItem: Column {
        spacing: 8

        Label { color: Theme.text; font.bold: true; text: "Export" }

        GridLayout {
            columns: 2
            width: parent.width
            Label { color: Theme.dimText; text: "Format" }
            ComboBox {
                id: formatBox
                Layout.fillWidth: true
                model: ["MP4 (H.264)", "MP4 (H.265)", "WebM (VP9)", "ProRes 422", "ProRes 4444 (alpha)", "GIF", "PNG sequence", "JPG sequence", "Still PNG", "Still JPG", "WAV audio"]
                Accessible.name: "Export format"
            }
            Label { color: Theme.dimText; text: "Width" }
            SpinBox { id: widthBox; Layout.fillWidth: true; from: 16; to: 8192; value: 1920 }
            Label { color: Theme.dimText; text: "Height" }
            SpinBox { id: heightBox; Layout.fillWidth: true; from: 16; to: 8192; value: 1080 }
            Label { color: Theme.dimText; text: "FPS" }
            ComboBox {
                id: fpsBox
                Layout.fillWidth: true
                editable: true
                model: ["24", "25", "30", "50", "60"]
                editText: "30"
                Accessible.name: "Frames per second"
            }
            Label { color: Theme.dimText; text: "Video bitrate (Mbps)" }
            SpinBox { id: bitrateBox; Layout.fillWidth: true; from: 1; to: 500; value: 12 }
            CheckBox { id: cbrBox; text: "Constant bitrate"; checked: true }
            CheckBox { id: alphaBox; text: "Alpha channel" }
            CheckBox { id: hwBox; text: "Hardware encode (VAAPI/NVENC)"; checked: true }
            CheckBox { id: audioBox; text: "Include audio" }
            Label { color: Theme.dimText; text: "Output file" }
            Row {
                Layout.fillWidth: true
                spacing: 4
                TextField {
                    id: pathField
                    width: parent.width - browse.width - 4
                    text: root.outputPath
                    placeholderText: "/home/user/video.mp4"
                }
                Button {
                    id: browse
                    text: "\u2026"
                    onClicked: outDialog.open()
                }
            }
        }

        Row {
            spacing: 8
            Button {
                text: "Add to queue"
                onClicked: {
                    var formats = ["mp4-h264", "mp4-h265", "webm-vp9", "prores422", "prores4444",
                        "gif", "png-sequence", "jpg-sequence", "still-png", "still-jpg", "wav"]
                    App.enqueueRender(App.currentCompId, {
                        format: formats[formatBox.currentIndex],
                        width: widthBox.value,
                        height: heightBox.value,
                        fps: parseFloat(fpsBox.editText),
                        videoBitrate: bitrateBox.value * 1000000,
                        cbr: cbrBox.checked,
                        alpha: alphaBox.checked,
                        hardware: hwBox.checked,
                        includeAudio: audioBox.checked,
                        outputPath: pathField.text
                    })
                }
                enabled: pathField.text.length > 0
                Accessible.name: "Add render job to queue"
            }
        }

        Label { color: Theme.text; font.bold: true; text: "Queue" }

        ListView {
            id: queueList
            width: parent.width
            height: 200
            model: App.renderJobs()
            clip: true
            delegate: Column {
                width: queueList.width
                spacing: 2
                Row {
                    spacing: 6
                    Label { color: Theme.text; text: modelData.name; elide: Text.ElideRight; width: queueList.width - 220 }
                    Label { color: Theme.dimText; text: modelData.status + " " + Math.round(modelData.progress * 100) + "%" }
                    Button { text: "\u23F8"; onClicked: App.pauseRender(modelData.id); Accessible.name: "Pause render" }
                    Button { text: "\u25B6"; onClicked: App.resumeRender(modelData.id); Accessible.name: "Resume render" }
                    Button { text: "\u2715"; onClicked: App.cancelRender(modelData.id); Accessible.name: "Cancel render" }
                }
                ProgressBar {
                    width: queueList.width
                    from: 0; to: 1
                    value: modelData.progress
                    Accessible.name: "Render progress"
                }
            }
        }

        Connections {
            target: App
            function onRenderJobsChanged() { queueList.model = App.renderJobs() }
        }
    }

    FileDialog {
        id: outDialog
        fileMode: FileDialog.SaveFile
        onAccepted: root.outputPath = selectedFile.toString().replace("file://", "")
    }
}
