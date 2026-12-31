#pragma once

#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QVariantMap>
#include <functional>

// What the window shows and changes. The k568 command does the talking to the
// keyboard; this runs it, with a password prompt (pkexec) when it needs one.
// Nothing reaches the keyboard before apply().
class Backend : public QObject {
    Q_OBJECT
    // "loading", "locked" (needs the password), "failed" or "ready".
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    // The names of the effects, as k568 calls them, plus "desligada" for off.
    Q_PROPERTY(QStringList effects READ effects NOTIFY changed)
    // The effect being edited: nome, velocidade, brilho, tem_cor, colorido, cor.
    Q_PROPERTY(QVariantMap effect READ effect NOTIFY changed)
    // True on the page that gives each key its own color.
    Q_PROPERTY(bool perKey READ perKey WRITE setPerKey NOTIFY changed)
    Q_PROPERTY(int group READ group WRITE setGroup NOTIFY changed)
    Q_PROPERTY(bool groupKnown READ groupKnown NOTIFY changed)
    Q_PROPERTY(QVariantMap keyColors READ keyColors NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)

public:
    // Tests pass a fake k568 and a fake pkexec.
    explicit Backend(const QString &command = {}, const QString &pkexec = "pkexec", QObject *parent = nullptr);

    QString state() const { return m_state; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    bool dirty() const;
    QStringList effects() const;
    QVariantMap effect() const;
    bool perKey() const { return m_perKey; }
    void setPerKey(bool on);
    int group() const { return m_group; }
    void setGroup(int group);
    bool groupKnown() const;
    QVariantMap keyColors() const;
    bool canUndo() const { return !m_undo.isEmpty(); }

    Q_INVOKABLE void load();
    Q_INVOKABLE void unlock();
    Q_INVOKABLE void apply();
    Q_INVOKABLE void selectEffect(const QString &name);
    // One setting of the selected effect: velocidade, brilho, colorido or cor.
    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    // Paints one key, or every key for "todas". A drag is one undo step: it
    // calls beginPaint() once and paint() for each key it crosses.
    Q_INVOKABLE void beginPaint();
    Q_INVOKABLE void paint(const QString &key, const QString &color);
    Q_INVOKABLE void undo();

signals:
    void changed();

private:
    using Done = std::function<void(int code, const QByteArray &out, const QByteArray &err)>;
    void run(const QStringList &arguments, Done done);
    void fail(const QString &error);
    QJsonObject current() const;
    int effectIndex(const QString &name) const;

    QString m_command;
    QString m_pkexec;
    bool m_elevated = false;
    QString m_state = "loading";
    bool m_busy = false;
    QString m_error;
    // The keyboard's own state, and the edited one. They differ while there is
    // something to apply.
    QJsonObject m_saved;
    QJsonObject m_edited;
    QString m_effect;
    bool m_perKey = false;
    int m_group = 1;
    struct Step {
        int group;
        QJsonObject colors;
    };
    QList<Step> m_undo;
};
