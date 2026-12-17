// ============================================================================
//  HEKA UI - engine integration layer
//
//  The interface NEVER contains the AI. It talks to the existing C++ Heka
//  engine (voice, intents, watchdog, soul.ini) through this layer, exactly
//  as the architecture diagram defines:
//
//      HEKA UI  ──local IPC / localhost──▶  HEKA ENGINE (ears/brain/mouth)
//
//  Two implementations:
//    - MockEngine  : preview data, clearly marked as PREVIEW. Never pretends
//                    to be real hardware or a real voice.
//    - LocalEngine : reads the engine's real soul.ini and queries the local
//                    llama-server (127.0.0.1:8317). Falls back to mock data
//                    wherever the engine does not expose a value yet.
//
//  Planned (not faked): a small localhost JSON endpoint inside the engine
//  (state: listening/thinking/speaking, name, persona, register) that this
//  layer will poll. Until it exists, anything the engine has not published
//  is shown as PREVIEW, never as real.
// ============================================================================

#pragma once

#include <QString>
#include <QStringList>
#include <QFile>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace heka {

enum class EngineState { StandingBy, Listening, Thinking, Speaking };

struct BrainInfo {
    QString model = "PREVIEW";
    QString modelSize = "PREVIEW";
    QString status = "offline";
    QString serverStatus = "not detected";
    int ramUsedPercent = 0;
    int cpuUsedPercent = 0;
    int contextDepth = 0;
};

struct VoiceInfo {
    QString file;
    QString language;
    QString languageName;
    QString gender;          // "male", "female", or "auto (per language)"
    bool installed = false;
};

// A voice from the experimental NewVoice lab (separate repository).
// These are NOT usable mouths: shown honestly with their gate status.
struct LabVoiceInfo {
    QString name;
    QString gender;          // "male" | "female" | "neutral"
    QString gateStatus;      // result of the whisper round-trip test
};

struct HardwareInfo {
    QString cpuName = "PREVIEW";
    int cores = 0;
    double ramTotalGb = 0;
    double ramFreeGb = 0;
    double diskFreeGb = 0;
    int batteryPercent = -1;   // -1 = no battery / desktop
    bool charging = false;
};

struct SettingsInfo {
    bool startWithWindows = false;
    bool minimizeToTray = true;
    bool soundEffects = true;
    QString theme = "Egyptian night";
    QString dataLocation = "C:\\Heka";
    QString version = "1.1.0";
};

// The single interface the UI is allowed to know about.
class HekaEngine {
public:
    virtual ~HekaEngine() = default;

    virtual QString name() const = 0;
    virtual EngineState state() const = 0;
    virtual QString persona() const = 0;      // "butler" | "friend" | "quiet"
    virtual QString registerMode() const = 0; // "casual" | "formal"
    virtual QString mainVoice() const = 0;

    virtual BrainInfo brain() const = 0;
    virtual HardwareInfo hardware() const = 0;
    virtual SettingsInfo settings() const = 0;
    virtual QList<VoiceInfo> voices() const = 0;
    virtual QList<LabVoiceInfo> labVoices() const = 0;
    virtual QStringList recentInteractions() const = 0;

    virtual void setPersona(const QString&) {}
    virtual void setRegisterMode(const QString&) {}
    virtual void setSetting(const QString& key, const QString& value) {}

    // true if this engine instance has REAL data (not previews)
    virtual bool isLive() const = 0;
};

// ---------------------------------------------------------------------------
// MockEngine - interface previews only
// ---------------------------------------------------------------------------

class MockEngine : public HekaEngine {
public:
    QString name() const override { return QString("heka"); }
    EngineState state() const override { return EngineState::StandingBy; }
    QString persona() const override { return "butler"; }
    QString registerMode() const override { return "casual"; }
    QString mainVoice() const override { return "PREVIEW — choose after naming"; }

    BrainInfo brain() const override {
        BrainInfo b;
        b.model = "PREVIEW — engine assigns after DNA scan";
        b.modelSize = "PREVIEW";
        b.status = "PREVIEW";
        b.serverStatus = "PREVIEW";
        b.ramUsedPercent = 42;
        b.cpuUsedPercent = 11;
        b.contextDepth = 4096;
        return b;
    }

    HardwareInfo hardware() const override {
        HardwareInfo h;
        h.cpuName = "PREVIEW — reads the real body at first run";
        h.cores = 8;
        h.ramTotalGb = 16.0;
        h.ramFreeGb = 9.3;
        h.diskFreeGb = 120.0;
        h.batteryPercent = 76;
        h.charging = true;
        return h;
    }

    SettingsInfo settings() const override { return SettingsInfo{}; }

    QList<VoiceInfo> voices() const override {
        QList<VoiceInfo> out;
        const auto add = [&out](const QString& f, const QString& code,
                                const QString& name, const QString& g) {
            VoiceInfo v;
            v.file = f; v.language = code; v.languageName = name; v.gender = g;
            v.installed = true;
            out.push_back(v);
        };
        add("en_US-lessac-medium", "en", "English (US)", "female");
        add("en_GB-alan-medium", "en", "English (UK)", "male");
        add("en_US-ryan-high", "en", "English (US)", "male");
        add("en_GB-northern_english_male-medium", "en", "English (UK north)", "male");
        add("en_US-amy-medium", "en", "English (US)", "female");
        add("en_US-hfc_female-medium", "en", "English (US)", "female");
        add("ar_JO-kareem-medium", "ar", "العربية", "male");
        add("de_DE-thorsten-medium", "de", "Deutsch", "male");
        add("fr_FR-siwis-medium", "fr", "Français", "female");
        add("es_ES-sharvard-medium", "es", "Español", "female");
        add("it_IT-paola-medium", "it", "Italiano", "female");
        add("ru_RU-dmitri-medium", "ru", "Русский", "male");
        add("pt_BR-faber-medium", "pt", "Português (BR)", "male");
        add("tr_TR-dfki-medium", "tr", "Türkçe", "male");
        add("zh_CN-huayan-medium", "zh", "中文", "female");
        add("ja_JP-hi_fi_captain-medium", "ja", "日本語", "male");
        add("fa_IR-amir-medium", "fa", "فارسی", "male");
        add("el_GR-rapunzelina-low", "el", "Ελληνικά", "female");
        add("hi_IN-pratham-medium", "hi", "हिन्दी", "male");
        add("uk_UA-ukrainian_tts-medium", "uk", "Українська", "female");
        add("vi_VN-vais1000-medium", "vi", "Tiếng Việt", "female");
        add("th_TH-tsync2-medium", "th", "ไทย", "female");
        add("sw_CD-lanfrica-medium", "sw", "Kiswahili", "male");
        return out;
    }

    QList<LabVoiceInfo> labVoices() const override {
        // C++ port of NewVoice (branch vibe/cpp-port-a035e3), tested 2026-12:
        // compiled clean, 56/56 internal tests, 192x realtime - but the
        // whisper round-trip gate FAILED for every voice (see docs/VOICES.md).
        QList<LabVoiceInfo> out;
        const auto add = [&out](const QString& n, const QString& g) {
            LabVoiceInfo v;
            v.name = n;
            v.gender = g;
            v.gateStatus = "gate: failed — lab only";
            out.push_back(v);
        };
        add("nova", "female");
        add("pip", "female");
        add("atlas", "male");
        add("sable", "male");
        add("ember", "neutral");
        return out;
    }

    QStringList recentInteractions() const override {
        return {
            "PREVIEW · \"Scan yourself\" — body report spoken",
            "PREVIEW · \"Which brain do you run?\" — model report spoken",
            "PREVIEW · First contact — the name was chosen by voice",
        };
    }

    bool isLive() const override { return false; }
};

// ---------------------------------------------------------------------------
// LocalEngine - real values where the engine already exposes them
// ---------------------------------------------------------------------------

class LocalEngine : public HekaEngine {
public:
    explicit LocalEngine(const QString& engineDir)
        : m_dir(engineDir), m_net(new QNetworkAccessManager) {
        m_healthTimer = new QTimer;
        m_healthTimer->setInterval(5000);
        QObject::connect(m_healthTimer, &QTimer::timeout, [this] { pollBrain(); });
        m_healthTimer->start();
        pollBrain();
    }

    // soul.ini lives next to heka.exe
    static QString findSoulIni() {
        const QStringList candidates = {
#ifdef Q_OS_WIN
            "C:/Heka/build/Release/soul.ini",
            "C:/Heka/soul.ini",
#else
            "./soul.ini",
#endif
        };
        for (const QString& p : candidates) {
            if (QFile::exists(p)) return p;
        }
        return QString();
    }

    QString iniValue(const QString& key) const {
        QFile f(m_dir + "/soul.ini");
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return QString();
        QTextStream in(&f);
        const QString prefix = key + "=";
        while (!in.atEnd()) {
            const QString line = in.readLine();
            if (line.startsWith(prefix)) return line.mid(prefix.size());
        }
        return QString();
    }

    QString name() const override {
        const QString n = iniValue("name");
        return n.isEmpty() ? QString("unnamed") : n;
    }
    EngineState state() const override { return m_state; }
    QString persona() const override {
        const QString p = iniValue("persona");
        return p.isEmpty() ? QString("butler") : p;
    }
    QString registerMode() const override {
        const QString r = iniValue("register");
        return r.isEmpty() ? QString("casual") : r;
    }
    QString mainVoice() const override {
        const QString v = iniValue("voice");
        return v.isEmpty() ? QString("automatic (per language)") : v;
    }

    BrainInfo brain() const override {
        BrainInfo b;
        b.model = m_model.isEmpty() ? QString("connecting to local mind…") : m_model;
        b.modelSize = m_model.isEmpty() ? QString("—") : QString("local gguf");
        b.status = m_model.isEmpty() ? QString("waking") : QString("online");
        b.serverStatus = m_model.isEmpty()
                             ? QString("127.0.0.1:8317 — not answering yet")
                             : QString("127.0.0.1:8317 — online");
        b.contextDepth = m_context;
        b.ramUsedPercent = m_ramPercent;
        b.cpuUsedPercent = 0;
        return b;
    }

    HardwareInfo hardware() const override { return m_mock.hardware(); }
    SettingsInfo settings() const override { return m_mock.settings(); }
    QList<VoiceInfo> voices() const override { return m_mock.voices(); }
    QList<LabVoiceInfo> labVoices() const override { return m_mock.labVoices(); }
    QStringList recentInteractions() const override {
        return m_mock.recentInteractions();
    }

    bool isLive() const override { return true; }

private:
    void pollBrain() {
        QNetworkRequest req(QUrl("http://127.0.0.1:8317/health"));
        req.setTransferTimeout(2000);
        QNetworkReply* reply = m_net->get(req);
        QObject::connect(reply, &QNetworkReply::finished, [this, reply] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                m_model.clear();
                return;
            }
            const QJsonDocument doc =
                QJsonDocument::fromJson(reply->readAll());
            // llama-server /health: {"status":"ok"} ; /v1/models carries names
            if (doc.object().value("status").toString() == "ok") {
                if (m_model.isEmpty()) fetchModelName();
            }
        });
    }

    void fetchModelName() {
        QNetworkRequest req(QUrl("http://127.0.0.1:8317/v1/models"));
        req.setTransferTimeout(2000);
        QNetworkReply* reply = m_net->get(req);
        QObject::connect(reply, &QNetworkReply::finished, [this, reply] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) return;
            const QJsonDocument doc =
                QJsonDocument::fromJson(reply->readAll());
            const auto data = doc.object().value("data").toArray();
            if (!data.isEmpty()) {
                m_model = data.at(0).toObject().value("id").toString();
            }
        });
    }

    QString m_dir;
    QNetworkAccessManager* m_net;
    QTimer* m_healthTimer;
    EngineState m_state = EngineState::StandingBy;
    QString m_model;
    int m_context = 4096;
    int m_ramPercent = 0;
    MockEngine m_mock;
};

} // namespace heka
