import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A janela principal. Em QML, você descreve como a tela deve ser, e ela se atualiza sozinha:
// em `visible: win.ready`, por exemplo, o item aparece assim que `ready` vira verdadeiro.
// `backend`, `theme` e `translator` são objetos em C++, entregues pelo main.cpp.
//
// Ordem do arquivo: estado, funções, atalhos, componentes, tela e janelinhas (sair e ajuda).
ApplicationWindow {
    id: win
    width: 1040
    height: 860
    minimumWidth: 820
    minimumHeight: 740
    visible: true
    title: "Redragon K568"   // marca e modelo não se traduzem
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool ready: backend.state === "ready"
    readonly property var effect: backend.effect
    // A cor do "pincel" na página tecla por tecla.
    property string brush: "ff0000"
    // Os atalhos de uma tecla param enquanto o código da cor é digitado ou há uma pergunta
    // aberta.
    readonly property bool shortcuts: !picker.typing && !quitDialog.opened
    readonly property bool editing: shortcuts && ready && !help.opened

    readonly property var effectNames: ({
        cobra: qsTr("Snake"), neon: qsTr("Neon"), reacao: qsTr("Reaction"), onda: qsTr("Wave"),
        fixo: qsTr("Fixed"), respirar: qsTr("Breathing"), arcoiris: qsTr("Rainbow"),
        relampago: qsTr("Flash"), chuva: qsTr("Raindrops"), roda: qsTr("Color wheel"),
        ondulacao: qsTr("Ripples"), estrelas: qsTr("Stars"), sombra: qsTr("Shadow"),
        desligada: qsTr("Off")
    })

    // Efeitos sem cor própria passam por várias.
    readonly property bool manyColors: effect.nome !== "desligada" && (effect.colorido || !effect.tem_cor)

    // As cores de cada tecla no desenho; o movimento dos efeitos não é mostrado.
    function effectColors() {
        const colors = {}
        const step = 1 / 18.25
        for (const key of keyboard.keys) {
            if (effect.nome === "desligada")
                colors[key.name] = "#000000"
            else if (manyColors)
                colors[key.name] = Qt.hsva(key.x * step, 0.85, 1, 1)
            else if (effect.cor !== "")
                colors[key.name] = "#" + effect.cor
        }
        return colors
    }
    function groupColors() {
        const colors = {}
        for (const name in backend.keyColors)
            colors[name] = "#" + backend.keyColors[name]
        return colors
    }
    // Anterior (-1) ou próximo (1). Somar o tamanho antes do resto (%) faz a lista dar a volta.
    function step(by) {
        const all = backend.effects
        backend.selectEffect(all[(all.indexOf(effect.nome) + by + all.length) % all.length])
    }
    function quit() { backend.dirty ? quitDialog.open() : Qt.quit() }

    // Fechar a janela também pergunta. `leaving` evita perguntar de novo depois que a
    // pessoa já confirmou.
    property bool leaving: false
    onClosing: close => {
        if (backend.dirty && !leaving) {
            close.accepted = false
            quitDialog.open()
        }
    }

    Shortcut { sequence: "?"; enabled: win.shortcuts; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: win.shortcuts; onActivated: win.quit() }
    Shortcut { sequence: "Space"; enabled: win.editing; onActivated: backend.apply() }
    Shortcut { sequence: "F5"; enabled: win.shortcuts && !backend.dirty; onActivated: backend.load() }
    Shortcut { sequence: "1"; enabled: win.editing; onActivated: backend.perKey = false }
    Shortcut { sequence: "2"; enabled: win.editing; onActivated: backend.perKey = true }
    Shortcut { sequence: "Left"; enabled: win.editing && !backend.perKey; onActivated: win.step(-1) }
    Shortcut { sequence: "Right"; enabled: win.editing && !backend.perKey; onActivated: win.step(1) }
    Shortcut { sequence: "A"; enabled: win.editing && backend.perKey; onActivated: win.paintAll() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: win.editing && backend.perKey; onActivated: backend.undo() }

    function paintAll() {
        backend.beginPaint()
        backend.paint("todas", brush)
    }

    // Um botão que fica marcado, usado nas páginas, nos efeitos e nos grupos.
    component Choice: Rectangle {
        id: choice
        property string text
        property bool current: false
        signal chosen()
        implicitWidth: caption.implicitWidth + 28
        implicitHeight: 36
        radius: Math.min(4, theme.radius)
        color: current ? theme.accent : mouse.containsMouse ? Qt.alpha(theme.foreground, 0.16)
                                                            : Qt.alpha(theme.foreground, 0.08)
        Label {
            id: caption
            anchors.centerIn: parent
            text: choice.text
            color: choice.current ? theme.accentForeground : theme.foreground
        }
        MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; onClicked: choice.chosen() }
    }

    // Um ajuste de 1 a 4 (velocidade ou brilho). Some quando vale 0: o efeito não o tem.
    component Level: RowLayout {
        id: level
        property string text
        property int value: 0
        signal moved(int value)
        visible: value > 0
        spacing: 12
        Label { text: level.text; Layout.preferredWidth: 100 }
        Repeater {
            model: 4
            delegate: Choice {
                required property int index
                implicitWidth: 40
                text: (index + 1).toLocaleString(Qt.locale(), "f", 0)
                current: level.value === index + 1
                onChosen: level.moved(index + 1)
            }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        // O que aparece antes de o teclado ser lido.
        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(parent.width - 64, 520)
            visible: !win.ready
            spacing: 24

            Label {
                objectName: "message"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                font.pixelSize: 18
                text: backend.state === "loading" ? qsTr("Reading the keyboard…")
                    : backend.state === "locked" ? qsTr("Reading and changing the keyboard needs your password.")
                    : backend.error
            }
            Button {
                id: unlockButton
                objectName: "unlock"
                Layout.alignment: Qt.AlignHCenter
                visible: backend.state !== "loading"
                text: backend.state === "locked" ? qsTr("Unlock") : qsTr("Try again")
                highlighted: true
                Material.roundedScale: theme.radius
                onClicked: backend.state === "locked" ? backend.unlock() : backend.load()
                contentItem: Label {
                    text: unlockButton.text
                    font: unlockButton.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            visible: win.ready
            enabled: !backend.busy
            spacing: 16

            Item { Layout.fillHeight: true; Layout.preferredHeight: 0 }

            Keyboard {
                id: keyboard
                objectName: "keyboard"
                Layout.fillWidth: true
                // É o primeiro a encolher numa janela baixa, para os controles e o Aplicar
                // continuarem visíveis.
                Layout.fillHeight: true
                Layout.minimumHeight: 160
                Layout.preferredHeight: implicitHeight
                Layout.maximumHeight: implicitHeight
                paintable: backend.perKey && !backend.busy
                colors: backend.perKey ? win.groupColors() : win.effectColors()
                onStrokeStarted: backend.beginPaint()
                onPainted: key => backend.paint(key, win.brush)
            }

            // O que mudar, e se o teclado já tem a mudança.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Choice {
                    objectName: "pageEffects"
                    text: qsTr("Effects")
                    current: !backend.perKey
                    onChosen: backend.perKey = false
                }
                Choice {
                    objectName: "pageKeys"
                    text: qsTr("Key by key")
                    current: backend.perKey
                    onChosen: backend.perKey = true
                }
                Label {
                    objectName: "status"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    wrapMode: Text.Wrap
                    color: backend.error !== "" ? (theme.colors.red || theme.foreground) : Qt.alpha(theme.foreground, 0.7)
                    text: backend.busy ? qsTr("Talking to the keyboard…")
                        : backend.error !== "" ? backend.error
                        : backend.dirty ? qsTr("Not on the keyboard yet") : qsTr("The keyboard is up to date")
                }
                Button {
                    Layout.leftMargin: 8
                    id: applyButton
                    objectName: "apply"
                    text: qsTr("Apply")
                    enabled: backend.dirty && !backend.busy
                    highlighted: true
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.apply()
                    contentItem: Label {
                        text: applyButton.text
                        font: applyButton.font
                        color: applyButton.enabled ? theme.accentForeground : Qt.alpha(theme.foreground, 0.4)
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: controls.implicitHeight + 40
                Layout.preferredHeight: controls.implicitHeight + 40
                Layout.maximumHeight: controls.implicitHeight + 80
                radius: Math.max(theme.radius, 4)
                color: Qt.alpha(theme.foreground, 0.04)
                border.color: Qt.alpha(theme.foreground, 0.12)

                ColumnLayout {
                    id: controls
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 16

                    Flow {
                        Layout.fillWidth: true
                        visible: !backend.perKey
                        spacing: 8
                        Repeater {
                            model: backend.effects
                            delegate: Choice {
                                required property string modelData
                                objectName: "effect-" + modelData
                                text: win.effectNames[modelData] || modelData
                                current: win.effect.nome === modelData
                                onChosen: backend.selectEffect(modelData)
                            }
                        }
                    }

                    RowLayout {
                        visible: backend.perKey
                        spacing: 8
                        Label { text: qsTr("Color set") }
                        Repeater {
                            model: 5
                            delegate: Choice {
                                required property int index
                                objectName: "group-" + (index + 1)
                                implicitWidth: 40
                                text: (index + 1).toLocaleString(Qt.locale(), "f", 0)
                                current: backend.group === index + 1
                                onChosen: backend.group = index + 1
                            }
                        }
                        Item { Layout.preferredWidth: 16 }
                        Choice { objectName: "paintAll"; text: qsTr("Paint every key"); onChosen: win.paintAll() }
                        Choice {
                            text: qsTr("Undo")
                            opacity: backend.canUndo ? 1 : 0.4
                            onChosen: backend.undo()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 176
                        Layout.preferredHeight: 176
                        spacing: 32

                        ColorPicker {
                            id: picker
                            objectName: "picker"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 132
                            visible: backend.perKey || win.effect.tem_cor
                            color: backend.perKey ? win.brush : win.effect.colorido ? "" : win.effect.cor
                            onPicked: color => {
                                if (backend.perKey)
                                    win.brush = color
                                else
                                    backend.set("cor", color)
                            }
                        }

                        ColumnLayout {
                            Layout.preferredWidth: 340
                            Layout.maximumWidth: 340
                            Layout.fillHeight: true
                            spacing: 12

                            Choice {
                                objectName: "colorful"
                                visible: !backend.perKey && win.effect.tem_cor
                                text: qsTr("Many colors")
                                current: win.effect.colorido
                                // Ao desmarcar, é preciso ter uma cor para voltar.
                                onChosen: win.effect.colorido
                                          ? backend.set("cor", win.effect.cor || "ff0000")
                                          : backend.set("colorido", true)
                            }
                            Level {
                                objectName: "speed"
                                visible: !backend.perKey && value > 0
                                text: qsTr("Speed")
                                value: win.effect.velocidade
                                onMoved: value => backend.set("velocidade", value)
                            }
                            Level {
                                objectName: "brightness"
                                visible: !backend.perKey && value > 0
                                text: qsTr("Brightness")
                                value: win.effect.brilho
                                onMoved: value => backend.set("brilho", value)
                            }
                            Label {
                                objectName: "note"
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                color: Qt.alpha(theme.foreground, 0.7)
                                visible: text !== ""
                                text: backend.perKey
                                      ? backend.groupKnown
                                        ? qsTr("Pick a color, then click or drag over the keys.")
                                        : qsTr("The keyboard can't tell its current colors. These are the factory ones, and applying a change replaces what sets %1 have now.").arg(win.pairOf(backend.group))
                                      : win.effect.tem_cor && !win.effect.colorido && win.effect.cor === ""
                                        ? qsTr("The keyboard can't tell its current color. It stays as it is until you pick another, and then the custom colors of every effect go back to the factory ones.")
                                        : ""
                            }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }
            // Numa janela alta, a sobra se divide entre cima e baixo.
            Item { Layout.fillHeight: true; Layout.preferredHeight: 0 }
        }
    }

    // Os grupos vão ao teclado em pares: 1 e 2, 3 e 4, e o 5 sozinho.
    function pairOf(group) {
        return group === 5 ? "5" : group > 2 ? "3, 4" : "1, 2"
    }

    Dialog {
        id: quitDialog
        objectName: "quitDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Quit without applying?")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.foreground
            radius: theme.radius
        }
        Label {
            width: Math.min(implicitWidth, 360)
            text: qsTr("Your changes aren't on the keyboard yet.")
            wrapMode: Text.Wrap
        }
        footer: DialogButtonBox {
            LayoutMirroring.enabled: win.rightToLeft
            background: null
            Button { text: qsTr("Keep editing"); flat: true; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Quit"); flat: true; DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: { win.leaving = true; Qt.quit() }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.foreground
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // Um Popup não herda o espelhamento da janela (idiomas da direita para a
            // esquerda), então o conteúdo dele o liga.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Apply to the keyboard") },
                    { keys: "1 / 2", action: qsTr("Effects or key by key") },
                    { keys: "← / →", action: qsTr("Previous or next effect") },
                    { keys: "A", action: qsTr("Paint every key") },
                    { keys: "Ctrl+Z", action: qsTr("Undo the painting") },
                    { keys: "F5", action: qsTr("Read the keyboard again") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24
                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
