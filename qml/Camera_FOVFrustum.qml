import QtQuick 2.15

Rectangle {
  width: parent ? parent.width : 320
  height: parent ? parent.height : 420
  color: "#f3f4f6"

  Column {
    anchors.fill: parent
    anchors.margins: 12
    spacing: 10

    Text {
      width: parent.width
      wrapMode: Text.Wrap
      text: FrustumGuiPlugin.cameraCount === 0
        ? "world 内に camera sensor が見つかっていません"
        : "描画したいカメラを選択してください"
      color: "#4b5563"
      font.pixelSize: 13
    }

    Rectangle {
      width: parent.width
      height: parent.height - y
      color: "#ffffff"
      border.width: 1
      border.color: "#d1d5db"
      radius: 6
      clip: true

      Flickable {
        anchors.fill: parent
        anchors.margins: 6
        contentWidth: width
        contentHeight: listColumn.height

        Column {
          id: listColumn
          width: parent.width
          spacing: 6

          Repeater {
            model: FrustumGuiPlugin.cameraList

            delegate: Rectangle {
              required property var modelData
              readonly property var cameraData: modelData
              width: listColumn.width
              height: topicText.visible ? 156 : 136
              radius: 6
              color: "#f9fafb"
              border.width: 1
              border.color: "#e5e7eb"

              Rectangle {
                x: 10
                y: 14
                width: 18
                height: 18
                radius: 3
                color: modelData.checked ? "#2563eb" : "#ffffff"
                border.width: 1
                border.color: modelData.checked ? "#2563eb" : "#9ca3af"

                Text {
                  anchors.centerIn: parent
                  text: modelData.checked ? "x" : ""
                  color: "#ffffff"
                  font.pixelSize: 12
                  font.bold: true
                }
              }

              Text {
                x: 38
                y: 12
                width: parent.width - 48
                text: modelData.name ? modelData.name : "(unnamed camera)"
                color: "#111827"
                font.pixelSize: 14
                font.bold: true
                elide: Text.ElideRight
              }

              Text {
                id: topicText
                x: 38
                y: 34
                width: parent.width - 48
                text: modelData.topic ? modelData.topic : ""
                visible: text.length > 0
                color: "#6b7280"
                font.pixelSize: 12
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 2
                elide: Text.ElideRight
              }

              Text {
                x: 38
                y: topicText.visible ? 58 : 34
                width: parent.width - 48
                color: "#4b5563"
                font.pixelSize: 12
                wrapMode: Text.WrapAnywhere
                text:
                  "hfov: " + Number(modelData.hfov).toFixed(3) +
                  "  vfov: " + Number(modelData.vfov).toFixed(3) + "\n" +
                  "aspect_ratio: " + Number(modelData.aspectRatio).toFixed(3) +
                  "  near: " + Number(modelData.nearClip).toFixed(3) +
                  "  far: " + Number(modelData.farClip).toFixed(3)
              }

              Row {
                x: 38
                y: topicText.visible ? 98 : 74
                spacing: 6

                Repeater {
                  model: [
                    "#ef4444", "#f59e0b", "#10b981",
                    "#3b82f6", "#8b5cf6", "#111827"
                  ]

                  delegate: Rectangle {
                    readonly property string swatchColor: modelData
                    width: 18
                    height: 18
                    radius: 9
                    color: swatchColor
                    border.width: swatchColor === cameraData.color ? 3 : 1
                    border.color: swatchColor === cameraData.color
                      ? "#111827" : "#d1d5db"

                    MouseArea {
                      anchors.fill: parent
                      onClicked: FrustumGuiPlugin.SetCameraColor(
                          cameraData.entity, swatchColor)
                    }
                  }
                }
              }

              Row {
                x: 38
                y: topicText.visible ? 122 : 98
                spacing: 8

                Text {
                  text: "width"
                  color: "#4b5563"
                  font.pixelSize: 12
                }

                Rectangle {
                  width: 22
                  height: 22
                  radius: 4
                  color: "#ffffff"
                  border.width: 1
                  border.color: "#cbd5e1"

                  Text {
                    anchors.centerIn: parent
                    text: "-"
                    color: "#111827"
                    font.pixelSize: 14
                  }

                  MouseArea {
                    anchors.fill: parent
                    onClicked: FrustumGuiPlugin.SetCameraLineWidth(
                        modelData.entity, Number(modelData.lineWidth) - 1)
                  }
                }

                Text {
                  text: Number(modelData.lineWidth).toFixed(0)
                  color: "#111827"
                  font.pixelSize: 12
                  width: 16
                  horizontalAlignment: Text.AlignHCenter
                }

                Rectangle {
                  width: 22
                  height: 22
                  radius: 4
                  color: "#ffffff"
                  border.width: 1
                  border.color: "#cbd5e1"

                  Text {
                    anchors.centerIn: parent
                    text: "+"
                    color: "#111827"
                    font.pixelSize: 14
                  }

                  MouseArea {
                    anchors.fill: parent
                    onClicked: FrustumGuiPlugin.SetCameraLineWidth(
                        modelData.entity, Number(modelData.lineWidth) + 1)
                  }
                }
              }

              MouseArea {
                x: 0
                y: 0
                width: parent.width
                height: topicText.visible ? 94 : 70
                onClicked: FrustumGuiPlugin.SetCameraChecked(
                    modelData.entity, !modelData.checked)
              }
            }
          }
        }
      }
    }
  }
}
