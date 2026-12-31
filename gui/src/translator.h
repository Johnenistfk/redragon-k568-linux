#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QJsonValue>
#include <QLocale>
#include <QReadWriteLock>
#include <QTimer>
#include <QTranslator>

// Acompanha o idioma escolhido no Omarchy. Cada catálogo é um JSON que liga o texto em
// inglês à tradução (i18n/pt-BR.json), então o QML usa só qsTr("Save") e o C++, tr("Save").
// Um texto com contagem, qsTr("%n clips", "", count), aponta para as formas de plural do
// idioma ({"one": ..., "other": ...}).
class Translator : public QTranslator {
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY changed)

public:
    explicit Translator(const QString &languageFile = {}, const QString &catalogDirectory = ":/i18n",
                        QObject *parent = nullptr);
    ~Translator() override;

    QString language() const;
    bool isEmpty() const override;
    QString translate(const char *context, const char *sourceText, const char *disambiguation = nullptr,
                      int n = -1) const override;

    static QString readLanguage(const QString &path);
    static QString pluralCategory(const QString &language, long long count);
    static QLocale formatLocale(const QString &language);

signals:
    void changed();

private:
    void reload();

    QString m_languageFile;
    QString m_catalogDirectory;
    // Uma tradução e o idioma de onde ela veio. Assim, um texto que caiu para o inglês usa
    // as regras de plural do inglês.
    struct Entry {
        QJsonValue value;
        QString language;
    };

    // translate() pode ser chamada de outra thread enquanto o catálogo é trocado; a trava
    // evita que uma leia pela metade o que a outra escreve.
    mutable QReadWriteLock m_lock;
    QString m_language;
    QHash<QString, Entry> m_strings;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
