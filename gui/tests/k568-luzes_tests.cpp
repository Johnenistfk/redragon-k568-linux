#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

// A k568 that notes how it was called and answers from files, and a pkexec
// that lets it past "locked" unless the prompt is "dismissed".
struct Fake {
    QTemporaryDir dir;
    QString command = dir.filePath("k568");
    QString pkexec = dir.filePath("pkexec");
    Fake() {
        const QByteArray cd = "#!/bin/bash\ncd '" + dir.path().toUtf8() + "'\n";
        script(command, cd + "[[ -e locked && -z $ROOT ]] && exit 2\n"
                             "[[ -e broken ]] && { echo 'k568: teclado sumiu' >&2; exit 1; }\n"
                             "echo \"$*\" >> calls\n[[ $1 == json ]] && cat state.json\nexit 0\n");
        script(pkexec, cd + "[[ -e dismiss ]] && exit 126\nROOT=1 exec \"$@\"\n");
        QByteArray group = "{\"conhecido\":false,\"cores\":{\"a\":\"000000\",\"esc\":\"ff0000\"}}";
        write(dir.filePath("state.json"),
              "{\"modo\":\"fixo\",\"grupo\":1,\"efeitos\":["
              "{\"nome\":\"fixo\",\"velocidade\":0,\"brilho\":3,\"tem_cor\":true,\"colorido\":false,\"cor\":\"\"},"
              "{\"nome\":\"neon\",\"velocidade\":3,\"brilho\":0,\"tem_cor\":false,\"colorido\":true,\"cor\":\"\"}],"
              "\"grupos\":[" + QByteArrayList(5, group).join(',') + "]}");
    }
    static void script(const QString &path, const QByteArray &text) {
        write(path, text);
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    QStringList calls() const {
        QFile file(dir.filePath("calls"));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList();
    }
};

} // namespace

class K568LuzesTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void readsTheKeyboard() {
        Fake fake;
        Backend backend(fake.command);
        backend.load();
        QTRY_COMPARE(backend.state(), QString("ready"));
        QCOMPARE(backend.effect().value("nome").toString(), QString("fixo"));
        QCOMPARE(backend.effects(), QStringList({"fixo", "neon", "desligada"}));
        QVERIFY(!backend.dirty());
        QCOMPARE(fake.calls(), QStringList("json"));
    }

    void writesOnlyWhatChanged() {
        Fake fake;
        Backend backend(fake.command);
        backend.load();
        QTRY_COMPARE(backend.state(), QString("ready"));

        // The unknown color isn't touched by a change of brightness.
        backend.set("brilho", 1);
        QVERIFY(backend.dirty());
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        QVERIFY(!backend.dirty());
        backend.set("cor", "00ff80");
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        backend.set("colorido", true);
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        // Back to a color the keyboard already had: it still has to be told.
        backend.set("cor", "00ff80");
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        backend.selectEffect("desligada");
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        QCOMPARE(fake.calls().mid(1), QStringList({"luz fixo --brilho 1", "luz fixo --cor 00ff80",
                                                   "luz fixo --cor colorido", "luz fixo --cor 00ff80",
                                                   "luz desligada"}));
        // Going back to what was saved leaves nothing to apply.
        backend.selectEffect("fixo");
        QVERIFY(backend.dirty());
        backend.selectEffect("desligada");
        QVERIFY(!backend.dirty());
    }

    void paintsAndUndoes() {
        Fake fake;
        Backend backend(fake.command);
        backend.load();
        QTRY_COMPARE(backend.state(), QString("ready"));
        backend.setPerKey(true);
        QVERIFY(!backend.groupKnown());
        backend.beginPaint();
        backend.paint("a", "010203");
        backend.paint("esc", "010203");
        QCOMPARE(backend.keyColors().value("a").toString(), QString("010203"));
        backend.undo();
        QCOMPARE(backend.keyColors().value("a").toString(), QString("000000"));
        QCOMPARE(backend.keyColors().value("esc").toString(), QString("ff0000"));
        QVERIFY(!backend.canUndo());
        backend.beginPaint();
        backend.paint("todas", "0000ff");
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        QVERIFY(!backend.dirty());
        QVERIFY(backend.groupKnown());
        // Written in pairs, so the second is known now and the third isn't.
        backend.setGroup(2);
        QVERIFY(backend.groupKnown());
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        backend.setGroup(3);
        QVERIFY(!backend.groupKnown());
        QCOMPARE(fake.calls().mid(1), QStringList({"jogo 1 a 0000ff esc 0000ff", "jogo 2"}));
    }

    void asksForThePassword() {
        Fake fake;
        QVERIFY(write(fake.dir.filePath("locked"), ""));
        Backend backend(fake.command, fake.pkexec);
        backend.load();
        QTRY_COMPARE(backend.state(), QString("locked"));
        // A dismissed prompt leaves it locked; asking again works.
        QVERIFY(write(fake.dir.filePath("dismiss"), ""));
        backend.unlock();
        QTRY_VERIFY(!backend.busy());
        QCOMPARE(backend.state(), QString("locked"));
        QFile::remove(fake.dir.filePath("dismiss"));
        backend.unlock();
        QTRY_COMPARE(backend.state(), QString("ready"));
        // Dismissed while applying: the change stays, to try again.
        QVERIFY(write(fake.dir.filePath("dismiss"), ""));
        backend.set("brilho", 2);
        backend.apply();
        QTRY_VERIFY(!backend.busy());
        QVERIFY(!backend.error().isEmpty());
        QVERIFY(backend.dirty());
    }

    void reportsFailures() {
        Backend missing("/nonexistent/k568");
        missing.load();
        QCOMPARE(missing.state(), QString("failed"));
        QVERIFY(missing.error().contains("make install"));

        Fake fake;
        QVERIFY(write(fake.dir.filePath("broken"), ""));
        Backend backend(fake.command);
        backend.load();
        QTRY_COMPARE(backend.state(), QString("failed"));
        QCOMPARE(backend.error(), QString("teclado sumiu"));
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Fake fake;
        Backend backend(fake.command);
        backend.load();

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto find = [&](const char *name) { return item(window->contentItem(), name); };
        auto click = [&](const char *name) {
            // Layouts settle when a frame is drawn; drawing one here means the
            // click lands where the item is, not where it was.
            window->grabWindow();
            auto *target = find(name);
            if (!target)
                qFatal("no item named %s", name);
            const QPointF center = target->mapToScene({target->width() / 2, target->height() / 2});
            QTest::mouseClick(window, Qt::LeftButton, {}, center.toPoint());
        };
        QTRY_COMPARE(backend.state(), QString("ready"));

        // Every key has its place, and none lies on another.
        const auto keys = find("keyboard")->property("keys").toList();
        QCOMPARE(keys.size(), 89);
        for (int i = 0; i < keys.size(); ++i)
            for (int j = 0; j < i; ++j) {
                auto box = [&](int k) {
                    const auto m = keys[k].toMap();
                    return QRectF(m["x"].toReal(), m["y"].toReal(), m["w"].toReal(), m["h"].toReal());
                };
                const QRectF both = box(i) & box(j);
                QVERIFY2(both.width() < 0.01 || both.height() < 0.01, qPrintable(keys[i].toMap()["name"].toString()));
            }

        // An effect's color: pick, apply with the keyboard.
        QTest::keyClick(window, Qt::Key_Space);   // nothing to apply yet
        click("swatch-00ffff");
        QCOMPARE(find("key-a")->property("light").value<QColor>(), QColor("#00ffff"));
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!backend.busy());
        QCOMPARE(fake.calls().mid(1), QStringList("luz fixo --cor 00ffff"));

        // The caption reads on the accent: black on the fallback yellow.
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(backend.effect().value("nome").toString(), QString("neon"));
        QCOMPARE(find("apply")->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());
        QVERIFY(!find("picker")->isVisible());
        QTest::keyClick(window, Qt::Key_Left);

        // Typing a color code isn't taken for shortcuts.
        click("hex");
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : {'1', '2', 'a', 'a', '0', '0'})
            QTest::keyClick(window, c);
        QVERIFY(!backend.perKey());
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(backend.effect().value("cor").toString(), QString("12aa00"));

        // Leaving with changes asks first, and Escape stays.
        auto *quit = window->findChild<QObject *>("quitDialog");
        QTest::keyClick(window, Qt::Key_Q);
        QTRY_VERIFY(quit->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!quit->property("visible").toBool());

        // Key by key: a click paints one key.
        QTest::keyClick(window, Qt::Key_2);
        QVERIFY(backend.perKey());
        QCoreApplication::processEvents();
        click("swatch-0000ff");
        click("key-a");
        QCOMPARE(backend.keyColors().value("a").toString(), QString("0000ff"));
        QCOMPARE(backend.keyColors().value("esc").toString(), QString("ff0000"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(backend.keyColors().value("a").toString(), QString("000000"));

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(K568LuzesTests)
#include "k568-luzes_tests.moc"
