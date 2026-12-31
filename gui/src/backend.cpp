#include "backend.h"

#include <QEventLoopLocker>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <memory>

namespace {
constexpr int noPermission = 2;   // código de saída do k568 quando falta permissão
const QString off = QStringLiteral("desligada");

QJsonObject groupOf(const QJsonObject &from, int group) {
    return from.value("grupos").toArray().at(group - 1).toObject();
}
} // namespace

Backend::Backend(const QString &command, const QString &pkexec, QObject *parent)
    : QObject(parent), m_command(command), m_pkexec(pkexec) {
    // Só procura em pastas do root, porque o pkexec executa este arquivo como root.
    if (m_command.isEmpty())
        m_command = QFile::exists("/usr/local/bin/k568") ? "/usr/local/bin/k568" : "/usr/bin/k568";
}

// Executa o k568 sem travar a janela. O QProcess devolve o controle na hora e avisa por um
// sinal quando o comando termina; aí a função `done` recebe o código de saída e os textos.
void Backend::run(const QStringList &arguments, Done done) {
    m_busy = true;
    m_error.clear();
    emit changed();

    auto *process = new QProcess(this);
    // Enquanto existir, o app não termina: fechar a janela no meio de uma gravação não pode
    // interrompê-la.
    auto lock = std::make_shared<QEventLoopLocker>();
    auto finish = [this, process, lock, done](int code) {
        m_busy = false;
        done(code, process->readAllStandardOutput(), process->readAllStandardError());
        emit changed();
        process->deleteLater();
    };
    connect(process, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus status) {
        finish(status == QProcess::NormalExit ? code : 1);
    });
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(-1);
    });
    if (m_elevated)
        process->start(m_pkexec, QStringList(m_command) + arguments);
    else
        process->start(m_command, arguments);
}

// Guarda a mensagem de erro para a janela mostrar.
void Backend::fail(const QString &error) {
    m_error = error.trimmed();
    if (m_error.startsWith("k568: "))
        m_error.remove(0, 6);
    if (m_error.isEmpty())
        m_error = tr("The k568 command failed.");
}

// Lê o estado do teclado com `k568 json`. O código de saída decide o que a janela mostra.
void Backend::load() {
    if (m_busy)
        return;
    m_state = "loading";
    if (!QFile::exists(m_command)) {
        m_state = "failed";
        m_error = tr("The k568 command isn't installed. In the project folder, run: sudo make install");
        emit changed();
        return;
    }
    run({"json"}, [this](int code, const QByteArray &out, const QByteArray &err) {
        // O pkexec devolve 126 se a pessoa fechou o pedido de senha e 127 se não foi
        // autorizada.
        if (code == noPermission || (m_elevated && (code == 126 || code == 127))) {
            m_elevated = false;
            m_state = "locked";
            return;
        }
        const QJsonObject read = QJsonDocument::fromJson(out).object();
        if (code != 0 || read.value("efeitos").toArray().isEmpty()
            || read.value("grupos").toArray().isEmpty()) {
            m_state = "failed";
            fail(QString::fromUtf8(err));
            return;
        }
        m_saved = m_edited = read;
        m_undo.clear();
        m_perKey = read.value("modo").toString() == "jogo";
        m_group = read.value("grupo").toInt(1);
        m_effect = m_perKey ? "fixo" : read.value("modo").toString();
        m_state = "ready";
    });
}

// Lê de novo, agora com pedido de senha. Daí em diante, todo comando passa pelo pkexec.
void Backend::unlock() {
    if (m_busy)
        return;
    m_elevated = true;
    load();
}

// O estado do teclado, como a janela o tem agora.
QJsonObject Backend::current() const {
    QJsonObject now = m_edited;
    now["modo"] = m_perKey ? QString("jogo") : m_effect;
    if (m_perKey)
        now["grupo"] = m_group;
    return now;
}

// Há algo a aplicar? Compara o conteúdo, então desfazer uma mudança conta como "nada mudou".
bool Backend::dirty() const {
    return m_state == "ready" && current() != m_saved;
}

QStringList Backend::effects() const {
    QStringList names;
    for (const auto &effect : m_edited.value("efeitos").toArray())
        names << effect.toObject().value("nome").toString();
    if (!names.isEmpty())
        names << off;
    return names;
}

int Backend::effectIndex(const QString &name) const {
    const QJsonArray all = m_edited.value("efeitos").toArray();
    for (int i = 0; i < all.size(); ++i)
        if (all[i].toObject().value("nome").toString() == name)
            return i;
    return -1;
}

QVariantMap Backend::effect() const {
    const int i = effectIndex(m_effect);
    if (i < 0)
        return {{"nome", off}, {"velocidade", 0}, {"brilho", 0}, {"tem_cor", false}, {"colorido", false}, {"cor", ""}};
    return m_edited.value("efeitos").toArray()[i].toObject().toVariantMap();
}

void Backend::selectEffect(const QString &name) {
    if (m_busy || (name != off && effectIndex(name) < 0))
        return;
    m_effect = name;
    emit changed();
}

// Um QJsonArray devolve cópias. Para mudar um item, é preciso tirar, alterar e pôr de volta,
// aqui e nas funções abaixo.
void Backend::set(const QString &key, const QVariant &value) {
    const int i = effectIndex(m_effect);
    if (m_busy || i < 0)
        return;
    QJsonArray all = m_edited.value("efeitos").toArray();
    QJsonObject effect = all[i].toObject();
    effect[key] = QJsonValue::fromVariant(value);
    if (key == "cor")
        effect["colorido"] = false;
    all[i] = effect;
    m_edited["efeitos"] = all;
    emit changed();
}

void Backend::setPerKey(bool on) {
    if (m_busy || on == m_perKey)
        return;
    m_perKey = on;
    emit changed();
}

void Backend::setGroup(int group) {
    if (m_busy || group == m_group || group < 1 || group > m_edited.value("grupos").toArray().size())
        return;
    m_group = group;
    emit changed();
}

bool Backend::groupKnown() const {
    return groupOf(m_edited, m_group).value("conhecido").toBool();
}

QVariantMap Backend::keyColors() const {
    return groupOf(m_edited, m_group).value("cores").toObject().toVariantMap();
}

void Backend::beginPaint() {
    if (m_busy)
        return;
    const QJsonObject colors = groupOf(m_edited, m_group).value("cores").toObject();
    if (m_undo.isEmpty() || m_undo.last().group != m_group || m_undo.last().colors != colors)
        m_undo.append({m_group, colors});
    if (m_undo.size() > 100)
        m_undo.removeFirst();
}

void Backend::paint(const QString &key, const QString &color) {
    if (m_busy)
        return;
    QJsonArray groups = m_edited.value("grupos").toArray();
    QJsonObject group = groups[m_group - 1].toObject();
    QJsonObject colors = group.value("cores").toObject();
    const QStringList keys = key == "todas" ? colors.keys() : QStringList(key);
    for (const QString &name : keys)
        if (colors.contains(name))
            colors[name] = color;
    group["cores"] = colors;
    groups[m_group - 1] = group;
    m_edited["grupos"] = groups;
    emit changed();
}

void Backend::undo() {
    if (m_busy || m_undo.isEmpty())
        return;
    const Step step = m_undo.takeLast();
    QJsonArray groups = m_edited.value("grupos").toArray();
    QJsonObject group = groups[step.group - 1].toObject();
    group["cores"] = step.colors;
    groups[step.group - 1] = group;
    m_edited["grupos"] = groups;
    m_group = step.group;
    emit changed();
}

// Compara o editado com o salvo e monta a linha de comando só com o que mudou. Exemplo:
//   k568 luz fixo --brilho 1 --cor 00ff80
// O estado salvo só é trocado se o comando der certo; se falhar, a mudança continua pendente.
void Backend::apply() {
    if (m_busy || !dirty())
        return;
    QStringList arguments;
    QJsonObject applied = m_saved;   // o que o teclado terá se der certo
    applied["modo"] = current().value("modo");

    if (m_perKey) {
        const QJsonObject group = groupOf(m_edited, m_group);
        const QJsonObject colors = group.value("cores").toObject();
        arguments << "jogo" << QString::number(m_group);
        applied["grupo"] = m_group;
        if (colors != groupOf(m_saved, m_group).value("cores").toObject()) {
            // Todas as teclas vão juntas. Assim o teclado fica igual à janela, mesmo onde
            // as cores de antes eram desconhecidas.
            for (auto it = colors.begin(); it != colors.end(); ++it)
                arguments << it.key() << it.value().toString();
            QJsonArray groups = applied.value("grupos").toArray();
            // Os grupos são gravados em pares: 1 e 2, 3 e 4, e o 5 sozinho.
            for (int i = (m_group - 1) / 2 * 2; i < (m_group - 1) / 2 * 2 + 2 && i < groups.size(); ++i) {
                QJsonObject saved = groups[i].toObject();
                saved["conhecido"] = true;
                if (i == m_group - 1)
                    saved["cores"] = colors;
                groups[i] = saved;
            }
            applied["grupos"] = groups;
        }
    } else {
        arguments << "luz" << m_effect;
        const int i = effectIndex(m_effect);
        if (i >= 0) {
            const QJsonObject effect = m_edited.value("efeitos").toArray()[i].toObject();
            const QJsonObject saved = m_saved.value("efeitos").toArray()[i].toObject();
            for (const QString key : {"velocidade", "brilho"})
                if (effect.value(key) != saved.value(key))
                    arguments << "--" + key << QString::number(effect.value(key).toInt());
            // Uma cor desconhecida só é trocada se a pessoa escolher outra.
            if (effect.value("colorido").toBool() && !saved.value("colorido").toBool())
                arguments << "--cor" << "colorido";
            else if (!effect.value("colorido").toBool() && !effect.value("cor").toString().isEmpty()
                     && (effect.value("cor") != saved.value("cor") || saved.value("colorido").toBool()))
                arguments << "--cor" << effect.value("cor").toString();
            QJsonArray all = applied.value("efeitos").toArray();
            all[i] = effect;
            applied["efeitos"] = all;
        }
    }

    run(arguments, [this, applied](int code, const QByteArray &, const QByteArray &err) {
        if (code == 0) {
            m_saved = applied;
            // O outro grupo do par também passou a ser conhecido.
            QJsonArray groups = m_edited.value("grupos").toArray();
            for (int i = 0; i < groups.size(); ++i) {
                QJsonObject group = groups[i].toObject();
                group["conhecido"] = groupOf(m_saved, i + 1).value("conhecido");
                groups[i] = group;
            }
            m_edited["grupos"] = groups;
        } else if (code == noPermission) {
            fail(tr("The keyboard was reconnected. Press F5 to read it again."));
        } else if (m_elevated && (code == 126 || code == 127)) {
            fail(tr("Nothing was changed: the password wasn't confirmed."));
        } else {
            fail(QString::fromUtf8(err));
        }
    });
}
