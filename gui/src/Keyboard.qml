import QtQuick
import QtQuick.Shapes

// Desenho do K568, iluminado pelas próprias cores. Como representa um objeto real, continua
// preto num tema claro e da esquerda para a direita em qualquer idioma.
Item {
    id: board

    // A cor de cada tecla, pelo nome. Se a tecla não estiver aqui, a cor é desconhecida.
    property var colors: ({})
    property bool paintable: false
    signal strokeStarted()
    signal painted(string key)

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    // As medidas são em larguras de tecla, então o desenho cresce com a janela. Aqui, o
    // quanto a carcaça passa das teclas e o cabo passa da carcaça.
    readonly property real side: 0.5
    readonly property real above: 1.05
    readonly property real below: 0.8
    readonly property real cable: 0.35
    readonly property real wide: 18.25 + 2 * side
    readonly property real tall: cable + above + 6.25 + below
    readonly property real unit: Math.min(width / wide, height / tall)
    implicitHeight: width / wide * tall

    readonly property var shifted: ({
        "apostrofo": "\"", "1": "!", "2": "@", "3": "#", "4": "$", "5": "%", "6": "¨", "7": "&", "8": "*",
        "9": "(", "0": ")", "menos": "_", "igual": "+", "acento": "`", "abre_colchete": "{",
        "fecha_colchete": "}", "til": "^", "barra_invertida": "|", "virgula": "<", "ponto": ">",
        "ponto_virgula": ":", "barra": "?"
    })

    // Cada linha: onde ela começa na vertical e, depois, nome, legenda e largura de cada
    // tecla. Um número sozinho é um espaço vazio. Os nomes são os de `k568 nomes`.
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
    // As linhas acima, convertidas numa lista de teclas com posição e tamanho.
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
        // O Enter é a única tecla que ocupa duas linhas.
        all.push({ name: "enter", cap: "⏎", x: 13.75, y: 2.25, w: 1.25, h: 2 })
        return all
    }

    // Qual tecla está neste ponto da tela, ou "" se nenhuma.
    function keyAt(px, py) {
        const x = (px - desk.x - area.x) / unit, y = (py - desk.y - area.y) / unit
        for (const key of keys)
            if (x >= key.x && x < key.x + key.w && y >= key.y && y < key.y + key.h)
                return key.name
        // A metade de cima do Enter avança um pouco para a esquerda.
        return x >= 13.5 && x < 13.75 && y >= 2.25 && y < 3.25 ? "enter" : ""
    }

    // Uma tecla: base escura, topo mais claro e a borda que pega a luz.
    component Cap: Rectangle {
        id: cap
        property color glow: "transparent"
        radius: board.unit * 0.12
        gradient: Gradient {
            GradientStop { position: 0; color: "#34363b" }
            GradientStop { position: 1; color: "#0d0e10" }
        }
        Rectangle {
            x: board.unit * 0.09
            y: board.unit * 0.05
            width: parent.width - 2 * x
            height: parent.height - board.unit * 0.2
            radius: board.unit * 0.1
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.tint("#2b2d32", Qt.alpha(cap.glow, cap.glow.a * 0.14)) }
                GradientStop { position: 1; color: Qt.tint("#1c1d21", Qt.alpha(cap.glow, cap.glow.a * 0.10)) }
            }
            border.width: 1
            border.color: Qt.alpha("#ffffff", 0.07)
        }
    }

    // O contorno do Enter, um "L" de cabeça para baixo: a parte de cima avança `arm` para a
    // esquerda e tem `armHeight` de altura. Todo canto tem raio r. O texto usa os comandos
    // de caminho do SVG: M move, L traça uma reta, A um arco e Z fecha.
    function enterPath(x, y, w, h, arm, armHeight, r) {
        const left = x - arm, right = x + w, low = y + h, step = y + armHeight
        const turn = (clockwise, tx, ty) => `A ${r} ${r} 0 0 ${clockwise} ${tx} ${ty} `
        return `M ${left + r} ${y} L ${right - r} ${y} ` + turn(1, right, y + r)
             + `L ${right} ${low - r} ` + turn(1, right - r, low)
             + `L ${x + r} ${low} ` + turn(1, x, low - r)
             + `L ${x} ${step + r} ` + turn(0, x - r, step)
             + `L ${left + r} ${step} ` + turn(1, left, step - r)
             + `L ${left} ${y + r} ` + turn(1, left + r, y) + "Z"
    }

    // A mesma tecla no formato do Enter, com as medidas de Cap.
    component EnterCap: Shape {
        id: enter
        property color glow: "transparent"
        readonly property real u: board.unit
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1
            fillGradient: LinearGradient {
                y2: enter.height
                GradientStop { position: 0; color: "#34363b" }
                GradientStop { position: 1; color: "#0d0e10" }
            }
            PathSvg {
                path: board.enterPath(0, 0, enter.width, enter.height, 0.25 * enter.u, 0.93 * enter.u, 0.12 * enter.u)
            }
        }
        ShapePath {
            strokeWidth: 1
            strokeColor: Qt.alpha("#ffffff", 0.07)
            fillGradient: LinearGradient {
                y2: enter.height
                GradientStop { position: 0; color: Qt.tint("#2b2d32", Qt.alpha(enter.glow, enter.glow.a * 0.14)) }
                GradientStop { position: 1; color: Qt.tint("#1c1d21", Qt.alpha(enter.glow, enter.glow.a * 0.10)) }
            }
            PathSvg {
                path: board.enterPath(0.09 * enter.u, 0.05 * enter.u, enter.width - 0.18 * enter.u,
                                      enter.height - 0.2 * enter.u, 0.25 * enter.u, 0.73 * enter.u, 0.1 * enter.u)
            }
        }
    }

    component Screw: Rectangle {
        width: board.unit * 0.3
        height: width
        radius: width / 2
        border.color: "#0a0a0b"
        gradient: Gradient {
            GradientStop { position: 0; color: "#b9bcc2" }
            GradientStop { position: 1; color: "#5b5e64" }
        }
        Rectangle {
            anchors.centerIn: parent
            width: parent.width * 0.4
            height: width
            radius: width / 2
            color: "#26272a"
        }
    }

    Item {
        id: desk
        width: board.wide * board.unit
        height: board.tall * board.unit
        anchors.centerIn: parent

        Rectangle {   // o cabo
            anchors.horizontalCenter: caseBody.horizontalCenter
            anchors.horizontalCenterOffset: -board.unit * 1.6
            width: board.unit * 0.24
            height: board.unit * (board.cable + 0.2)
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#0e0f11" }
                GradientStop { position: 0.4; color: "#4a4d53" }
                GradientStop { position: 1; color: "#0e0f11" }
            }
        }

        Rectangle {
            id: caseBody
            y: board.cable * board.unit
            width: parent.width
            height: parent.height - y
            radius: board.unit * 0.3
            border.width: 1
            border.color: "#3d4046"
            gradient: Gradient {
                GradientStop { position: 0.00; color: "#2a2c30" }
                GradientStop { position: 0.08; color: "#1d1e22" }
                GradientStop { position: 0.92; color: "#141518" }
                GradientStop { position: 0.925; color: "#26282c" }   // a borda da frente
                GradientStop { position: 1.00; color: "#0b0c0d" }
            }

            Screw { x: board.unit * 0.3; y: board.unit * 0.3 }
            Screw { x: parent.width - width - board.unit * 0.3; y: board.unit * 0.3 }

            Rectangle {   // a plaquinha
                anchors.horizontalCenter: parent.horizontalCenter
                y: board.unit * 0.17
                width: board.unit * 2.1
                height: board.unit * 0.62
                radius: board.unit * 0.08
                color: "#101114"
                border.color: "#8d9198"
                border.width: Math.max(1, board.unit * 0.03)
                Text {
                    anchors.centerIn: parent
                    text: "K568"
                    color: "#e3e5e9"
                    font.pixelSize: Math.max(6, board.unit * 0.34)
                    font.bold: true
                    font.letterSpacing: board.unit * 0.08
                }
            }

            Repeater {   // luzes do Caps Lock e do Scroll Lock
                model: ["A", "S"]
                delegate: Row {
                    required property string modelData
                    required property int index
                    x: board.unit * (15.7 + index * 1.2)
                    y: board.unit * 0.38
                    spacing: board.unit * 0.1
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: board.unit * 0.12
                        height: width
                        radius: width / 2
                        color: "#4b4e54"
                    }
                    Text {
                        text: modelData
                        color: "#777a81"
                        font.pixelSize: Math.max(5, board.unit * 0.22)
                    }
                }
            }
        }

        Rectangle {   // o rebaixo onde ficam as teclas
            x: area.x - board.unit * 0.12
            y: area.y - board.unit * 0.12
            width: area.width + board.unit * 0.24
            height: area.height + board.unit * 0.24
            radius: board.unit * 0.16
            color: "#090a0b"
        }

        Item {
            id: area
            x: board.side * board.unit
            y: (board.cable + board.above) * board.unit
            width: 18.25 * board.unit
            height: 6.25 * board.unit

            // A luz que escapa em volta de cada tecla. Fica toda abaixo das teclas, para
            // que a de uma não cubra a vizinha.
            Repeater {
                // A parte de cima do Enter também dá luz.
                model: board.keys.concat([{ name: "enter", x: 13.5, y: 2.25, w: 0.5, h: 1 }])
                delegate: Item {
                    id: halo
                    required property var modelData
                    readonly property color light: board.colors[modelData.name] || "transparent"
                    // Uma tecla apagada não dá luz, e uma escura dá pouca.
                    readonly property real strength: light.a * Math.max(light.r, light.g, light.b)
                    x: modelData.x * board.unit
                    y: modelData.y * board.unit
                    width: modelData.w * board.unit
                    height: modelData.h * board.unit
                    visible: strength > 0
                    Repeater {
                        model: [[0.10, 0.12], [0.04, 0.25], [-0.01, 0.65]]
                        delegate: Rectangle {
                            required property var modelData
                            anchors.fill: parent
                            anchors.margins: -modelData[0] * board.unit
                            radius: board.unit * 0.18
                            color: Qt.alpha(halo.light, modelData[1] * halo.strength)
                        }
                    }
                }
            }

            Repeater {
                model: board.keys
                delegate: Item {
                    id: key
                    required property var modelData
                    objectName: "key-" + modelData.name
                    readonly property bool known: board.colors[modelData.name] !== undefined
                    readonly property color light: known ? board.colors[modelData.name] : "transparent"
                    readonly property bool lit: known && light.r + light.g + light.b > 0.02
                    // Um pouco mais clara, para o azul puro ser legível no preto.
                    readonly property color ink: lit ? Qt.tint(light, "#38ffffff") : known ? "#5d6067" : "#c9ccd2"
                    readonly property real gap: board.unit * 0.035
                    x: modelData.x * board.unit + gap
                    y: modelData.y * board.unit + gap
                    width: modelData.w * board.unit - 2 * gap
                    height: modelData.h * board.unit - 2 * gap

                    Cap {
                        anchors.fill: parent
                        visible: key.modelData.name !== "enter"
                        glow: key.lit ? key.light : "transparent"
                    }
                    Loader {
                        anchors.fill: parent
                        active: key.modelData.name === "enter"
                        sourceComponent: EnterCap { glow: key.lit ? key.light : "transparent" }
                    }

                    Row {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: -board.unit * 0.05
                        spacing: board.unit * 0.12
                        Text {
                            text: key.modelData.cap
                            color: key.ink
                            font.bold: true
                            font.pixelSize: Math.max(6, board.unit * (text.length > 1 ? 0.24 : 0.36))
                        }
                        Text {
                            visible: text !== ""
                            text: board.shifted[key.modelData.name] || ""
                            color: Qt.alpha(key.ink, 0.75)
                            font.bold: true
                            font.pixelSize: Math.max(6, board.unit * 0.3)
                        }
                    }
                    Rectangle {   // o traço da barra de espaço
                        visible: key.modelData.name === "espaco"
                        anchors.centerIn: parent
                        width: board.unit * 0.9
                        height: Math.max(1, board.unit * 0.06)
                        radius: height / 2
                        color: key.ink
                    }
                }
            }
        }
    }

    // Uma só área de mouse para o teclado inteiro, em vez de uma por tecla: assim, dá para
    // arrastar de uma tecla para outra sem soltar o botão.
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
