import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Shade square, hue bar, hex field and ready-made colors. `picked` fires only
// when the user changes the color, never when it is shown from outside.
RowLayout {
    id: picker

    property string color: ""          // rrggbb, or empty when unknown
    signal picked(string color)
    readonly property bool typing: hex.activeFocus

    // Kept apart from the color, or grey would lose its hue under the mouse.
    property real hue: 0
    property real saturation: 0
    property real value: 0
    spacing: 16

    function hexOf(c) { return c.toString().slice(-6) }
    function show() {
        if (color === "" || color === hexOf(Qt.hsva(hue, saturation, value, 1)))
            return
        const c = Qt.color("#" + color)
        if (c.hsvHue >= 0)
            hue = c.hsvHue
        saturation = c.hsvSaturation
        value = c.hsvValue
    }
    function choose() { picked(hexOf(Qt.hsva(hue, saturation, value, 1))) }
    onColorChanged: show()
    Component.onCompleted: show()

    Rectangle {
        id: shade
        objectName: "shade"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 120
        color: Qt.hsva(picker.hue, 1, 1, 1)
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ffffffff" }
                GradientStop { position: 1; color: "#00ffffff" }
            }
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: "#00000000" }
                GradientStop { position: 1; color: "#ff000000" }
            }
        }
        Rectangle {
            visible: picker.color !== ""
            x: picker.saturation * shade.width - 7
            y: (1 - picker.value) * shade.height - 7
            width: 14
            height: 14
            radius: 7
            color: "transparent"
            border.color: picker.value > 0.6 && picker.saturation < 0.5 ? "black" : "white"
            border.width: 2
        }
        MouseArea {
            anchors.fill: parent
            preventStealing: true
            function touch(mouse) {
                picker.saturation = Math.max(0, Math.min(1, mouse.x / width))
                picker.value = 1 - Math.max(0, Math.min(1, mouse.y / height))
                picker.choose()
            }
            onPressed: mouse => touch(mouse)
            onPositionChanged: mouse => touch(mouse)
        }
    }

    Rectangle {
        id: hueBar
        Layout.preferredWidth: 22
        Layout.fillHeight: true
        gradient: Gradient {
            GradientStop { position: 0.000; color: "#ff0000" }
            GradientStop { position: 0.167; color: "#ffff00" }
            GradientStop { position: 0.333; color: "#00ff00" }
            GradientStop { position: 0.500; color: "#00ffff" }
            GradientStop { position: 0.667; color: "#0000ff" }
            GradientStop { position: 0.833; color: "#ff00ff" }
            GradientStop { position: 1.000; color: "#ff0000" }
        }
        Rectangle {
            x: -3
            width: parent.width + 6
            height: 4
            y: picker.hue * (parent.height - height)
            color: theme.foreground
            border.color: theme.background
        }
        MouseArea {
            anchors.fill: parent
            preventStealing: true
            function touch(mouse) {
                picker.hue = Math.max(0, Math.min(0.999, mouse.y / height))
                // From black, grey or an unknown color, a hue alone shows nothing.
                if (picker.saturation === 0 || picker.value === 0)
                    picker.saturation = picker.value = 1
                picker.choose()
            }
            onPressed: mouse => touch(mouse)
            onPositionChanged: mouse => touch(mouse)
        }
    }

    ColumnLayout {
        Layout.fillHeight: true
        Layout.fillWidth: false
        spacing: 12

        TextField {
            id: hex
            objectName: "hex"
            Layout.preferredWidth: 238
            placeholderText: qsTr("Color code")
            text: picker.color
            maximumLength: 7
            validator: RegularExpressionValidator { regularExpression: /#?[0-9a-fA-F]{6}/ }
            onAccepted: {
                picker.picked(text.replace("#", "").toLowerCase())
                focus = false
            }
            Keys.onEscapePressed: focus = false
            // Typing breaks the binding, so leaving the field restores it.
            onActiveFocusChanged: if (!activeFocus) text = Qt.binding(() => picker.color)
        }
        GridLayout {
            columns: 6
            rowSpacing: 8
            columnSpacing: 8
            Repeater {
                model: ["ff0000", "ff8000", "ffff00", "00ff00", "00ffff", "0000ff", "8000ff", "ff00ff",
                        "ffffff", "ff4040", "40a0ff", "000000"]
                delegate: Rectangle {
                    required property string modelData
                    objectName: "swatch-" + modelData
                    implicitWidth: 33
                    implicitHeight: 28
                    radius: Math.min(4, theme.radius)
                    color: "#" + modelData
                    border.color: picker.color === modelData ? theme.accent : Qt.alpha(theme.foreground, 0.3)
                    border.width: picker.color === modelData ? 3 : 1
                    MouseArea { anchors.fill: parent; onClicked: picker.picked(modelData) }
                }
            }
        }
        Item { Layout.fillHeight: true }
    }
}
