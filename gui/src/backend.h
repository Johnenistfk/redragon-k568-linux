#pragma once

#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QVariantMap>
#include <functional>

// O que a janela mostra e muda. Quem fala com o teclado é o comando k568; esta classe o
// executa, com pedido de senha (pkexec) quando precisa. Nada chega ao teclado antes de
// apply(). Q_PROPERTY é um valor que o QML lê; Q_INVOKABLE é uma função que ele pode
// chamar; e o sinal changed avisa a tela de que algo mudou.
class Backend : public QObject {
    Q_OBJECT
    // "loading" (lendo), "locked" (precisa da senha), "failed" (falhou) ou "ready"
    // (pronto).
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    // Os nomes dos efeitos, como o k568 os chama, mais "desligada".
    Q_PROPERTY(QStringList effects READ effects NOTIFY changed)
    // O efeito em edição: nome, velocidade, brilho, tem_cor, colorido, cor.
    Q_PROPERTY(QVariantMap effect READ effect NOTIFY changed)
    // Verdadeiro na página que dá uma cor a cada tecla.
    Q_PROPERTY(bool perKey READ perKey WRITE setPerKey NOTIFY changed)
    Q_PROPERTY(int group READ group WRITE setGroup NOTIFY changed)
    Q_PROPERTY(bool groupKnown READ groupKnown NOTIFY changed)
    Q_PROPERTY(QVariantMap keyColors READ keyColors NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)

public:
    // Os testes passam um k568 e um pkexec falsos.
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
    // Um ajuste do efeito escolhido: velocidade, brilho, colorido ou cor.
    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    // Pinta uma tecla, ou todas com "todas". Arrastar conta como um só passo do desfazer:
    // chama beginPaint() uma vez e paint() para cada tecla no caminho.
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
    // O estado do teclado e o editado na janela. Se forem diferentes, há algo a aplicar.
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
