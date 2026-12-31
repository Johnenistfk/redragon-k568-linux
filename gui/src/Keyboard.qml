import QtQuick
import QtQuick.Controls

// The keyboard as it sits on the desk. It is a drawing of a real object, so it
// stays left to right in every language.
Item {
    id: board

    // The color of each key by name, and one for keys not in it.
    property var colors: ({})
    property color unknown: "#808080"
    property bool paintable: false
    signal strokeStarted()
    signal painted(string key)

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    readonly property real unit: Math.min(width / 18.25, height / 6.25)
    implicitHeight: width / 18.25 * 6.25

    // One row a line: where it starts, then name, cap and width of each key,
    // in key widths. A number alone is a gap.
    readonly property var rows: [
        [0, "esc", "Esc", 1, 1, "f1", "F1", 1, "f2", "F2", 1, "f3", "F3", 1, "f4", "F4", 1, 0.5,
         "f5", "F5", 1, "f6", "F6", 1, "f7", "F7", 1, "f8", "F8", 1, 0.5,
         "f9", "F9", 1, "f10", "F10", 1, "f11", "F11", 1, "f12", "F12", 1, 0.25,
         "printscreen", "PrtSc", 1, "scrolllock", "ScrLk", 1, "pause", "Pause", 1],
        [1.25, "apostrofo", "'", 1, "1", "1", 1, "2", "2", 1, "3", "3", 1, "4", "4", 1, "5", "5", 1,
         "6", "6", 1, "7", "7", 1, "8", "8", 1, "9", "9", 1, "0", "0", 1, "menos", "-", 1, "igual", "=", 1,
         "backspace", "⌫", 2, 0.25, "insert", "Ins", 1, "home", "Home", 1, "pageup", "PgUp", 1],
        [2.25, "tab", "Tab", 1.5, "q", "Q", 1, "w", "W", 1, "e", "E", 1, "r", "R", 1, "t", "T", 1, "y", "Y", 1,
         "u", "U", 1, "i", "I", 1, "o", "O", 1, "p", "P", 1, "acento", "´", 1, "abre_colchete", "[", 1, 1.75,
         "delete", "Del", 1, "end", "End", 1, "pagedown", "PgDn", 1],
        [3.25, "capslock", "Caps", 1.75, "a", "A", 1, "s", "S", 1, "d", "D", 1, "f", "F", 1, "g", "G", 1,
         "h", "H", 1, "j", "J", 1, "k", "K", 1, "l", "L", 1, "cedilha", "Ç", 1, "til", "~", 1,
         "fecha_colchete", "]", 1],
        [4.25, "shift", "⇧", 1.25, "barra_invertida", "\\", 1, "z", "Z", 1, "x", "X", 1, "c", "C", 1, "v", "V", 1,
         "b", "B", 1, "n", "N", 1, "m", "M", 1, "virgula", ",", 1, "ponto", ".", 1, "ponto_virgula", ";", 1,
         "barra", "/", 1, "shift_dir", "⇧", 1.75, 1.25, "cima", "↑", 1],
        [5.25, "ctrl", "Ctrl", 1.25, "super", "❖", 1.25, "alt", "Alt", 1.25, "espaco", "", 6.25,
         "altgr", "AltGr", 1.25, "fn", "Fn", 1.25, "menu", "☰", 1.25, "ctrl_dir", "Ctrl", 1.25, 0.25,
         "esquerda", "←", 1, "baixo", "↓", 1, "direita", "→", 1]
    ]
    readonly property var keys: {
        const all = []
        for (const row of rows) {
            let x = 0
            for (let i = 1; i < row.length;) {
                if (typeof row[i] === "number") {
                    x += row[i++]
                } else {
                    all.push({ name: row[i], cap: row[i + 1], x: x, y: row[0], w: row[i + 2], h: 1 })
                    x += row[i + 2]
                    i += 3
                }
            }
        }
        // Enter is the one key that takes two rows.
        all.push({ name: "enter", cap: "⏎", x: 13.75, y: 2.25, w: 1.25, h: 2 })
        return all
    }

    function keyAt(px, py) {
        const x = (px - area.x) / unit, y = (py - area.y) / unit
        for (const key of keys)
            if (x >= key.x && x < key.x + key.w && y >= key.y && y < key.y + key.h)
                return key.name
        return ""
    }

    Item {
        id: area
        width: 18.25 * board.unit
        height: 6.25 * board.unit
        anchors.centerIn: parent

        Repeater {
            model: board.keys
            delegate: Rectangle {
                required property var modelData
                objectName: "key-" + modelData.name
                readonly property color light: board.colors[modelData.name] || board.unknown
                x: modelData.x * board.unit + 2
                y: modelData.y * board.unit + 2
                width: modelData.w * board.unit - 4
                height: modelData.h * board.unit - 4
                radius: Math.min(4, theme.radius)
                color: light
                // Keeps an unlit (black) key visible on a dark window.
                border.color: Qt.alpha(theme.foreground, 0.25)
                border.width: 1

                Label {
                    anchors.centerIn: parent
                    text: modelData.cap
                    font.pixelSize: Math.max(8, board.unit * 0.27)
                    // The see-through "unknown" shows the window behind it.
                    color: parent.light.a < 1 ? theme.foreground
                         : 0.299 * parent.light.r + 0.587 * parent.light.g + 0.114 * parent.light.b > 0.55
                           ? "#000000" : "#ffffff"
                }
            }
        }
    }

    MouseArea {
        objectName: "painter"
        anchors.fill: parent
        enabled: board.paintable
        preventStealing: true
        cursorShape: enabled ? Qt.CrossCursor : Qt.ArrowCursor
        property string last: ""
        function touch(mouse) {
            const key = board.keyAt(mouse.x, mouse.y)
            if (key !== "" && key !== last)
                board.painted(key)
            last = key
        }
        onPressed: mouse => { last = ""; board.strokeStarted(); touch(mouse) }
        onPositionChanged: mouse => touch(mouse)
    }
}
