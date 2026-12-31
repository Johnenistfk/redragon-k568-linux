// k568-luzes: a janela que escolhe as luzes do teclado Redragon K568RGB-2. Aqui só se
// montam as peças: tema, idioma, backend (a lógica) e a tela (Main.qml).

#include <QGuiApplication>
#include <QFile>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("k568-luzes");
    app.setApplicationVersion("0.1.0");

    // Liga a janela ao k568-luzes.desktop, para o sistema mostrar o ícone certo. A cópia
    // embutida do ícone serve para rodar direto de build/ e precisa do qt6-svg.
    app.setDesktopFileName("k568-luzes");
    app.setWindowIcon(QIcon::fromTheme("k568-luzes", QIcon(":/k568-luzes.svg")));

    QQuickStyle::setStyle("Material");

    // Instalado antes de qualquer tradução; todo qsTr() é refeito quando o idioma do
    // Omarchy muda. O teclado só é vendido com layout brasileiro, então a janela fala
    // português até alguém escolher um idioma no Omarchy.
    const QString picked = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/omarchy/language";
    Translator translator(QFile::exists(picked) ? picked : QString(":/default-language"));
    app.installTranslator(&translator);

    Theme theme;
    // K568_COMMAND troca o comando k568 por um falso, para ver a janela sem mexer no
    // teclado.
    Backend backend(qEnvironmentVariable("K568_COMMAND"));
    backend.load();

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // O `omarchy agent look app` roda o app sem tela com estas variáveis, para tirar uma
    // foto da janela: ajusta o tamanho (OMARCHY_LOOK_SIZE), aperta as teclas de
    // OMARCHY_LOOK_KEYS, salva a imagem e sai.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
