// ============================================================================
//  HEKA UI - the face of the unnamed
//
//  A premium dark desktop interface for the existing Heka engine.
//  Voice is the only door: there is NO text input, NO chat box, NO command
//  line anywhere in this program. It observes and it configures; the
//  conversation itself stays spoken, handled by the engine.
//
//  Stack: Qt 6 Widgets, single window, QPainter animations capped at 30 fps.
//  All engine data arrives through ui/src/engine.h (MockEngine = PREVIEW,
//  LocalEngine = real soul.ini + local llama-server).
// ============================================================================

#include <QApplication>
#include <QCheckBox>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QMouseEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <random>

#include "engine.h"

// ----------------------------------------------------------------------------
// palette
// ----------------------------------------------------------------------------
namespace palette {
const QColor Background  ("#080B12");
const QColor Surface      ("#101722");
const QColor SurfaceHi    ("#16202F");
const QColor Gold         ("#D6AD55");
const QColor GoldSoft     (214, 173, 85, 70);
const QColor Turquoise    ("#36D6CB");
const QColor TurquoiseSoft(54, 214, 203, 70);
const QColor Text         ("#E9EDF5");
const QColor Muted        ("#8491A3");
const QColor Line         (214, 173, 85, 38);
const double Pi          = 3.14159265358979323846;
} // namespace palette

QString stateText(heka::EngineState s) {
    switch (s) {
        case heka::EngineState::Listening:  return "I'm listening...";
        case heka::EngineState::Thinking:   return "Thinking...";
        case heka::EngineState::Speaking:   return "Speaking...";
        case heka::EngineState::StandingBy: return "Standing by.";
    }
    return "Standing by.";
}

// ----------------------------------------------------------------------------
// AI core - the glowing heart of the home screen
//
// One 30 fps timer drives everything: breathing glow, two counter-rotating
// rings, orbiting gold particles, turquoise energy pulses. The reaction to
// the engine state (listening / thinking / speaking) is drawn in the same
// paint pass, so the whole animation costs one repaint per frame and stops
// whenever the widget is hidden.
// ----------------------------------------------------------------------------
class CoreWidget : public QWidget {
public:
    explicit CoreWidget(heka::HekaEngine* engine, QWidget* parent = nullptr)
        : QWidget(parent), m_engine(engine) {
        setMinimumSize(360, 360);
        std::mt19937 rng(7);
        for (int i = 0; i < 26; ++i) {
            Particle p;
            p.angle = rng() % 360;
            p.radius = 0.55 + (rng() % 100) / 100.0 * 0.30;
            p.size = 1.2 + (rng() % 100) / 100.0 * 1.8;
            p.speed = 0.25 + (rng() % 100) / 100.0 * 0.55;
            m_particles.push_back(p);
        }
        m_timer = new QTimer(this);
        m_timer->setInterval(33);
        connect(m_timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    }

    void start() { if (!m_timer->isActive()) m_timer->start(); }
    void stop()  { m_timer->stop(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const QRectF area = QRectF(rect());
        const QPointF c = area.center();
        const double R = std::min(width(), height()) * 0.42;
        const double t = m_tick * 0.016;
        m_tick += 1;

        const heka::EngineState st = m_engine->state();
        const bool listening = st == heka::EngineState::Listening;
        const bool speaking = st == heka::EngineState::Speaking;
        const bool thinking = st == heka::EngineState::Thinking;

        const double breathe = 0.5 + 0.5 * std::sin(t * 1.4);

        // ambient halo
        QRadialGradient halo(c, R * 1.75);
        QColor haloCol = listening ? palette::Turquoise : palette::Gold;
        haloCol.setAlpha(int(26 + breathe * 22));
        halo.setColorAt(0.0, haloCol);
        halo.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.setBrush(halo);
        p.setPen(Qt::NoPen);
        p.drawEllipse(c, R * 1.75, R * 1.75);

        // outer gold ring, rotating
        p.save();
        p.translate(c);
        p.rotate(t * 14.0);
        QPen ring(palette::Gold);
        ring.setWidth(2);
        ring.setCapStyle(Qt::RoundCap);
        p.setPen(ring);
        p.setBrush(Qt::NoBrush);
        const int segments = 24;
        for (int i = 0; i < segments; ++i) {
            const double a0 = i * (360.0 / segments);
            p.drawArc(QRectF(-R, -R, 2 * R, 2 * R), int(a0 * 16), int(4.4 * 16));
        }
        p.restore();

        // inner turquoise ring, counter-rotating
        p.save();
        p.translate(c);
        p.rotate(-t * 23.0);
        QPen inner(palette::Turquoise);
        inner.setWidth(1);
        p.setPen(inner);
        const double r2 = R * 0.78;
        const int seg2 = 16;
        for (int i = 0; i < seg2; ++i) {
            const double a0 = i * (360.0 / seg2);
            p.drawArc(QRectF(-r2, -r2, 2 * r2, 2 * r2), int(a0 * 16), int(6 * 16));
        }
        p.restore();

        // orbiting gold particles
        for (Particle& pa : m_particles) {
            pa.angle += pa.speed * (thinking ? 2.6 : 1.0);
            const double a = qDegreesToRadians(pa.angle);
            const double rr = R * pa.radius;
            const double x = c.x() + rr * std::cos(a);
            const double y = c.y() + rr * std::sin(a) * 0.92;
            QColor pc(listening ? palette::Turquoise : palette::Gold);
            pc.setAlpha(90 + int(60 * std::sin(t * 2 + pa.angle)));
            p.setBrush(pc);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(x, y), pa.size, pa.size);
        }

        // energy pulses
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 3; ++i) {
            const double phase = std::fmod(t * 0.35 + i / 3.0, 1.0);
            QColor pc = palette::Turquoise;
            pc.setAlpha(int(70 * (1.0 - phase)));
            p.setBrush(pc);
            p.drawEllipse(c, R * (0.3 + 0.62 * phase), R * (0.3 + 0.62 * phase));
        }

        // core: breathing sun-disc with an ankh of light
        const double coreR = R * (0.30 + 0.02 * breathe);
        QRadialGradient core(c, coreR);
        core.setColorAt(0.0, QColor(255, 244, 214, 235));
        core.setColorAt(0.45, palette::Gold);
        core.setColorAt(1.0, QColor(214, 173, 85, 0));
        p.setBrush(core);
        p.drawEllipse(c, coreR, coreR);

        p.setPen(QPen(QColor(8, 11, 18, 160), 2.2));
        p.setBrush(Qt::NoBrush);
        const double w = coreR * 0.62;
        p.drawLine(QPointF(c.x() - w, c.y()), QPointF(c.x() + w, c.y()));
        p.drawLine(QPointF(c.x(), c.y() - w * 0.72), QPointF(c.x(), c.y() + w * 0.72));
        p.drawEllipse(c, w * 0.40, w * 0.40);

        // state visuals: listening halo arcs / speaking waveform
        if (listening) {
            QPen wave(palette::Turquoise);
            wave.setWidth(2);
            p.setPen(wave);
            for (int i = 1; i <= 3; ++i) {
                const double rr = coreR + 10 + i * 9 +
                                  4 * std::sin(t * 6 + i);
                p.drawEllipse(c, rr, rr);
            }
        }
        if (speaking) {
            QPen wave(palette::Gold);
            wave.setWidth(3);
            wave.setCapStyle(Qt::RoundCap);
            p.setPen(wave);
            const int bars = 22;
            for (int i = 0; i < bars; ++i) {
                const double fx = c.x() - (bars - 1) * 5 + i * 10;
                const double h =
                    6 + 26 * std::fabs(std::sin(t * 7 + i * 0.9));
                p.drawLine(QPointF(fx, c.y() + R * 0.58 - h / 2),
                           QPointF(fx, c.y() + R * 0.58 + h / 2));
            }
        }
    }

private:
    struct Particle {
        double angle;
        double radius;
        double size;
        double speed;
    };

    heka::HekaEngine* m_engine;
    QTimer* m_timer;
    std::vector<Particle> m_particles;
    long m_tick = 0;
};

// ----------------------------------------------------------------------------
// small painted icons for the sidebar (no icon fonts, no image assets)
// ----------------------------------------------------------------------------
using IconPainter = std::function<void(QPainter&, const QRectF&)>;

IconPainter iconHome() {
    return [](QPainter& p, const QRectF& r) {
        QPainterPath path;
        path.moveTo(r.left(), r.center().y());
        path.lineTo(r.center().x(), r.top());
        path.lineTo(r.right(), r.center().y());
        p.drawPath(path);
        p.drawRect(QRectF(r.left() + r.width() * 0.22,
                          r.center().y() + r.height() * 0.08,
                          r.width() * 0.56, r.height() * 0.36));
    };
}
IconPainter iconBrain() {
    return [](QPainter& p, const QRectF& r) {
        p.drawEllipse(QRectF(r.left() + 2, r.top() + r.height() * 0.18,
                             r.width() * 0.46, r.height() * 0.64));
        p.drawEllipse(QRectF(r.right() - r.width() * 0.46 - 2,
                             r.top() + r.height() * 0.18,
                             r.width() * 0.46, r.height() * 0.64));
        p.drawLine(QPointF(r.center().x(), r.top() + r.height() * 0.12),
                   QPointF(r.center().x(), r.bottom() - r.height() * 0.12));
    };
}
IconPainter iconVoice() {
    return [](QPainter& p, const QRectF& r) {
        const double cy = r.center().y();
        for (int i = 0; i < 5; ++i) {
            const double x = r.left() + r.width() * (0.12 + i * 0.19);
            const double h = r.height() * (i == 2 ? 0.9 : 0.45 + 0.15 * (i % 2));
            p.drawLine(QPointF(x, cy - h / 2), QPointF(x, cy + h / 2));
        }
    };
}
IconPainter iconPersona() {
    return [](QPainter& p, const QRectF& r) {
        p.drawEllipse(QRectF(r.left(), r.top() + r.height() * 0.10,
                             r.width(), r.height() * 0.55));
        p.drawRect(QRectF(r.left() + r.width() * 0.3, r.bottom() - r.height() * 0.28,
                          r.width() * 0.4, r.height() * 0.22));
    };
}
IconPainter iconLanguages() {
    return [](QPainter& p, const QRectF& r) {
        p.drawEllipse(r);
        p.drawEllipse(QRectF(r.left() + r.width() * 0.28, r.top(),
                             r.width() * 0.44, r.height()));
        p.drawLine(QPointF(r.left(), r.center().y()),
                   QPointF(r.right(), r.center().y()));
    };
}
IconPainter iconHardware() {
    return [](QPainter& p, const QRectF& r) {
        p.drawRect(QRectF(r.left() + r.width() * 0.2, r.top() + r.height() * 0.2,
                          r.width() * 0.6, r.height() * 0.6));
        for (int i = 0; i < 3; ++i) {
            const double x = r.left() + r.width() * (0.32 + i * 0.18);
            p.drawLine(QPointF(x, r.top()), QPointF(x, r.top() + r.height() * 0.2));
            p.drawLine(QPointF(x, r.bottom() - r.height() * 0.2),
                       QPointF(x, r.bottom()));
        }
    };
}
IconPainter iconSettings() {
    return [](QPainter& p, const QRectF& r) {
        p.drawEllipse(QRectF(r.left() + r.width() * 0.3, r.top() + r.height() * 0.3,
                             r.width() * 0.4, r.height() * 0.4));
        const int n = 8;
        for (int i = 0; i < n; ++i) {
            const double a = i * (2 * palette::Pi / n);
            p.drawLine(QPointF(r.center().x() + r.width() * 0.32 * std::cos(a),
                               r.center().y() + r.height() * 0.32 * std::sin(a)),
                       QPointF(r.center().x() + r.width() * 0.48 * std::cos(a),
                               r.center().y() + r.height() * 0.48 * std::sin(a)));
        }
    };
}
IconPainter iconEye() {
    return [](QPainter& p, const QRectF& r) {
        QPainterPath upper;
        upper.moveTo(r.left(), r.center().y());
        upper.quadTo(r.center().x(), r.top() - r.height() * 0.18,
                     r.right(), r.center().y());
        p.drawPath(upper);
        QPainterPath lower;
        lower.moveTo(r.left(), r.center().y());
        lower.quadTo(r.center().x(), r.bottom() + r.height() * 0.18,
                     r.right(), r.center().y());
        p.drawPath(lower);
        p.drawEllipse(r.adjusted(r.width() * 0.3, r.height() * 0.22,
                                 -r.width() * 0.3, -r.height() * 0.22));
    };
}

// ----------------------------------------------------------------------------
// panel helper - a glass card
// ----------------------------------------------------------------------------
QFrame* glassPanel() {
    QFrame* f = new QFrame;
    f->setObjectName("glass");
    return f;
}

QLabel* makeTitle(const QString& text) {
    QLabel* l = new QLabel(text);
    l->setObjectName("screenTitle");
    return l;
}

QLabel* makeCaption(const QString& text) {
    QLabel* l = new QLabel(text);
    l->setObjectName("caption");
    l->setWordWrap(true);
    return l;
}

QLabel* previewBadge() {
    QLabel* l = new QLabel("PREVIEW DATA");
    l->setObjectName("previewBadge");
    l->setToolTip("Demo values shown until this panel is wired to the live engine.");
    return l;
}

// ----------------------------------------------------------------------------
// home screen
// ----------------------------------------------------------------------------
class HomeScreen : public QWidget {
public:
    HomeScreen(heka::HekaEngine* engine) : m_engine(engine) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(14);

        m_core = new CoreWidget(engine);
        root->addWidget(m_core, 1, Qt::AlignHCenter);

        m_name = new QLabel(engine->name());
        m_name->setObjectName("heroName");
        m_name->setAlignment(Qt::AlignCenter);
        root->addWidget(m_name);

        m_status = new QLabel(stateText(engine->state()));
        m_status->setObjectName("statusLine");
        m_status->setAlignment(Qt::AlignCenter);
        root->addWidget(m_status);

        auto* hotkey = new QLabel("CTRL + ALT + J   —   voice only, there is nothing to type");
        hotkey->setObjectName("hotkeyLine");
        hotkey->setAlignment(Qt::AlignCenter);
        root->addWidget(hotkey);

        root->addSpacing(8);
        root->addWidget(makeCaption("Recent voice interactions"), 0, Qt::AlignLeft);

        auto* cards = new QHBoxLayout;
        cards->setSpacing(12);
        for (const QString& line : engine->recentInteractions()) {
            auto* card = glassPanel();
            auto* lay = new QVBoxLayout(card);
            lay->setContentsMargins(14, 12, 14, 12);
            auto* lbl = new QLabel(line);
            lbl->setObjectName("historyCard");
            lbl->setWordWrap(true);
            lay->addWidget(lbl);
            cards->addWidget(card, 1);
        }
        root->addLayout(cards);

        auto* timer = new QTimer(this);
        timer->setInterval(1000);
        connect(timer, &QTimer::timeout, this, [this] {
            m_status->setText(stateText(m_engine->state()));
            m_name->setText(m_engine->name());
        });
        timer->start();
    }

    void showEvent(QShowEvent* e) override { m_core->start(); QWidget::showEvent(e); }
    void hideEvent(QHideEvent* e) override { m_core->stop(); QWidget::hideEvent(e); }

private:
    heka::HekaEngine* m_engine;
    CoreWidget* m_core;
    QLabel* m_name;
    QLabel* m_status;
};

// ----------------------------------------------------------------------------
// brain screen
// ----------------------------------------------------------------------------
class MeterBar : public QWidget {
public:
    MeterBar(const QString& label) : m_label(label) {
        setFixedHeight(46);
    }
    void setValue(int v) { m_value = v; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(palette::Muted);
        p.setFont(font());
        p.drawText(QRect(0, 0, width(), 18), Qt::AlignLeft,
                   m_label + QString("   %1%").arg(m_value));
        const double y = 30;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 14));
        p.drawRoundedRect(QRectF(0, y, width(), 8), 4, 4);
        QLinearGradient g(0, 0, width(), 0);
        g.setColorAt(0, palette::Gold);
        g.setColorAt(1, palette::Turquoise);
        p.setBrush(g);
        p.drawRoundedRect(QRectF(0, y, width() * m_value / 100.0, 8), 4, 4);
    }
private:
    QString m_label;
    int m_value = 0;
};

class BrainScreen : public QWidget {
public:
    BrainScreen(heka::HekaEngine* engine) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(14);
        root->addWidget(makeTitle("Brain"));
        root->addWidget(makeCaption("The local mind. It never leaves this machine."));

        const heka::BrainInfo b = engine->brain();

        auto* top = new QHBoxLayout;
        top->setSpacing(14);

        auto* modelCard = glassPanel();
        auto* ml = new QVBoxLayout(modelCard);
        ml->setContentsMargins(18, 16, 18, 16);
        auto* model = new QLabel(b.model);
        model->setObjectName("bigValue");
        ml->addWidget(model);
        ml->addWidget(new QLabel("Local intelligence " + b.status +
                                 " — running entirely on your device"));
        if (!engine->isLive()) ml->addWidget(previewBadge());
        top->addWidget(modelCard, 2);

        auto* serverCard = glassPanel();
        auto* sl = new QVBoxLayout(serverCard);
        sl->setContentsMargins(18, 16, 18, 16);
        auto* dot = new QLabel("◉");
        dot->setObjectName(b.serverStatus.contains("online") ? "dotOk" : "dotWarn");
        sl->addWidget(dot, 0, Qt::AlignLeft);
        sl->addWidget(new QLabel(b.serverStatus));
        sl->addWidget(new QLabel(QString("Context depth: %1").arg(b.contextDepth)));
        top->addWidget(serverCard, 1);
        root->addLayout(top);

        m_ram = new MeterBar("RAM");
        m_ram->setValue(b.ramUsedPercent);
        root->addWidget(m_ram);
        m_cpu = new MeterBar("CPU");
        m_cpu->setValue(b.cpuUsedPercent);
        root->addWidget(m_cpu);

        root->addWidget(makeCaption("Model selection — available local minds"));
        auto* row = new QHBoxLayout;
        row->setSpacing(12);
        const QStringList models = {"llama-3.2-1b (lean)", "qwen3-4b (balanced)", "qwen3-8b (deep)"};
        for (const QString& m : models) {
            auto* card = glassPanel();
            auto* cl = new QVBoxLayout(card);
            cl->setContentsMargins(14, 12, 14, 12);
            auto* lbl = new QLabel(m);
            lbl->setObjectName("modelCard");
            cl->addWidget(lbl);
            cl->addWidget(new QLabel("chosen automatically by the DNA scan"));
            row->addWidget(card, 1);
        }
        root->addLayout(row);
        root->addStretch(1);
    }
private:
    MeterBar* m_ram;
    MeterBar* m_cpu;
};

// ----------------------------------------------------------------------------
// voice screen
// ----------------------------------------------------------------------------
class VoiceScreen : public QWidget {
public:
    VoiceScreen(heka::HekaEngine* engine) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(12);
        root->addWidget(makeTitle("Voice"));
        root->addWidget(makeCaption(QString(
            "The name gives the voice. Current: %1 — chosen by voice at the "
            "naming ritual, remembered in soul.ini.").arg(engine->mainVoice())));

        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto* host = new QWidget;
        auto* grid = new QGridLayout(host);
        grid->setSpacing(10);

        const QList<heka::VoiceInfo> voices = engine->voices();
        for (int i = 0; i < voices.size(); ++i) {
            const heka::VoiceInfo& v = voices.at(i);
            auto* card = glassPanel();
            auto* cl = new QVBoxLayout(card);
            cl->setContentsMargins(14, 12, 14, 12);
            auto* name = new QLabel(v.languageName);
            name->setObjectName("voiceName");
            cl->addWidget(name);
            cl->addWidget(new QLabel(v.file));
            cl->addWidget(new QLabel(QString("gender: %1 · code: %2 %3")
                                     .arg(v.gender, v.language,
                                          v.installed ? "· installed" : "· not installed")));
            // waveform strip
            auto* wave = new WaveStrip;
            cl->addWidget(wave);
            grid->addWidget(card, i / 3, i % 3);
        }
        scroll->setWidget(host);
        root->addWidget(scroll, 1);

        // experimental voices from the NewVoice lab (separate repository).
        // Honest by design: shown with their real gate status; they are not
        // usable mouths until they pass the intelligibility test.
        root->addWidget(makeCaption(
            "Experimental — NewVoice lab (C++ port). These voices failed the "
            "whisper round-trip gate and cannot speak for Heka yet. Shown as "
            "research, not as options."));
        auto* labRow = new QHBoxLayout;
        labRow->setSpacing(10);
        for (const heka::LabVoiceInfo& lv : engine->labVoices()) {
            auto* card = glassPanel();
            auto* cl = new QVBoxLayout(card);
            cl->setContentsMargins(12, 10, 12, 10);
            auto* n = new QLabel(lv.name);
            n->setObjectName("voiceName");
            cl->addWidget(n);
            cl->addWidget(new QLabel(QString("%1 · %2").arg(lv.gender, lv.gateStatus)));
            labRow->addWidget(card, 1);
        }
        root->addLayout(labRow);
    }

private:
    class WaveStrip : public QWidget {
    public:
        WaveStrip() {
            setFixedHeight(26);
            auto* t = new QTimer(this);
            t->setInterval(80);
            connect(t, &QTimer::timeout, this, [this] { m_phase += 0.7; update(); });
            t->start();
        }
    protected:
        void paintEvent(QPaintEvent*) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            QPen pen(palette::Turquoise);
            pen.setWidth(2);
            pen.setCapStyle(Qt::RoundCap);
            p.setPen(pen);
            const double cy = height() / 2.0;
            for (int x = 4; x < width() - 4; x += 7) {
                const double h = 3 + 8 * std::fabs(std::sin(m_phase + x * 0.09));
                p.drawLine(QPointF(x, cy - h), QPointF(x, cy + h));
            }
        }
    private:
        double m_phase = 0;
    };
};

// ----------------------------------------------------------------------------
// personality screen
// ----------------------------------------------------------------------------
class PersonalityScreen : public QWidget {
public:
    PersonalityScreen(heka::HekaEngine* engine) : m_engine(engine) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(12);
        root->addWidget(makeTitle("Personality"));
        root->addWidget(makeCaption(
            "How it treats you. Changes are spoken too — this panel shows the choice."));

        m_cards["butler"] = makePersonaCard("Butler",
            "Polite, sharp, quietly witty. It calls you sir.");
        m_cards["friend"] = makePersonaCard("Friend",
            "Casual, warm, playful. No honorifics, no stiffness.");
        m_cards["quiet"] = makePersonaCard("Quiet",
            "Minimal and precise. Short answers, no small talk.");
        auto* row = new QHBoxLayout;
        row->setSpacing(12);
        for (const QString& k : {"butler", "friend", "quiet"}) row->addWidget(m_cards[k]);
        root->addLayout(row);

        root->addWidget(makeCaption("Speaking register"));
        m_casual = makeRegisterCard("Casual — the natural spoken tongue",
            "Egyptian colloquial Arabic, easy contractions, natural talk.");
        m_formal = makeRegisterCard("Formal — the strict standard",
            "فصحى, formal English, no slang, in every language.");
        auto* row2 = new QHBoxLayout;
        row2->setSpacing(12);
        row2->addWidget(m_casual);
        row2->addWidget(m_formal);
        root->addLayout(row2);
        root->addStretch(1);
        refresh();
    }

private:
    QFrame* makePersonaCard(const QString& title, const QString& desc) {
        auto* card = glassPanel();
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(18, 16, 18, 16);
        auto* t = new QLabel(title);
        t->setObjectName("cardTitle");
        cl->addWidget(t);
        cl->addWidget(new QLabel(desc));
        return card;
    }
    QFrame* makeRegisterCard(const QString& title, const QString& desc) {
        auto* card = glassPanel();
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(18, 16, 18, 16);
        auto* t = new QLabel(title);
        t->setObjectName("cardTitle");
        cl->addWidget(t);
        cl->addWidget(new QLabel(desc));
        return card;
    }
    void refresh() {
        const QString p = m_engine->persona();
        for (auto it = m_cards.begin(); it != m_cards.end(); ++it) {
            it.value()->setProperty("selected", it.key() == p);
            it.value()->style()->unpolish(it.value());
            it.value()->style()->polish(it.value());
        }
        const QString r = m_engine->registerMode();
        m_casual->setProperty("selected", r == "casual");
        m_formal->setProperty("selected", r == "formal");
        for (QFrame* f : {m_casual, m_formal}) {
            f->style()->unpolish(f);
            f->style()->polish(f);
        }
    }
    heka::HekaEngine* m_engine;
    QHash<QString, QFrame*> m_cards;
    QFrame* m_casual = nullptr;
    QFrame* m_formal = nullptr;
};

// ----------------------------------------------------------------------------
// languages screen
// ----------------------------------------------------------------------------
class LanguagesScreen : public QWidget {
public:
    LanguagesScreen(heka::HekaEngine* engine) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(12);
        root->addWidget(makeTitle("Languages"));
        root->addWidget(makeCaption(
            "About 100 languages understood. 19 spoken out of the box. "
            "Language detection is automatic — it answers in the language you spoke."));

        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto* host = new QWidget;
        auto* grid = new QGridLayout(host);
        grid->setSpacing(10);

        const QList<heka::VoiceInfo> voices = engine->voices();
        for (int i = 0; i < voices.size(); ++i) {
            const heka::VoiceInfo& v = voices.at(i);
            auto* card = glassPanel();
            auto* cl = new QHBoxLayout(card);
            cl->setContentsMargins(14, 12, 14, 12);
            auto* left = new QVBoxLayout;
            auto* name = new QLabel(v.languageName + QString("  ·  %1").arg(v.language));
            name->setObjectName("voiceName");
            left->addWidget(name);
            left->addWidget(new QLabel("recognition: whisper ✓   ·   voice: piper ✓"));
            cl->addLayout(left, 1);
            auto* badge = new QLabel("spoken");
            badge->setObjectName("langBadge");
            cl->addWidget(badge);
            grid->addWidget(card, i / 3, i % 3);
        }
        scroll->setWidget(host);
        root->addWidget(scroll, 1);
    }
};

// ----------------------------------------------------------------------------
// hardware screen - the body DNA
// ----------------------------------------------------------------------------
class RingGauge : public QWidget {
public:
    RingGauge(const QString& label) : m_label(label) { setMinimumSize(120, 140); }
    void setValue(double frac) { m_value = frac; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF c(width() / 2.0, 58);
        const double R = 44;
        QPen base(QColor(255, 255, 255, 16));
        base.setWidth(6);
        p.setPen(base);
        p.drawEllipse(c, R, R);
        QPen val(palette::Gold);
        val.setWidth(6);
        val.setCapStyle(Qt::RoundCap);
        p.setPen(val);
        p.drawArc(QRectF(c.x() - R, c.y() - R, 2 * R, 2 * R), 90 * 16,
                  int(-360 * 16 * std::clamp(m_value, 0.0, 1.0)));
        p.setPen(palette::Text);
        p.drawText(QRectF(0, c.y() - 14, width(), 28), Qt::AlignCenter,
                   QString("%1%").arg(int(m_value * 100)));
        p.setPen(palette::Muted);
        p.drawText(QRectF(0, 116, width(), 20), Qt::AlignCenter, m_label);
    }
private:
    QString m_label;
    double m_value = 0;
};

class HardwareScreen : public QWidget {
public:
    HardwareScreen(heka::HekaEngine* engine) {
        const heka::HardwareInfo h = engine->hardware();
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(14);
        auto* titleRow = new QHBoxLayout;
        titleRow->addWidget(makeTitle("Hardware — the body"));
        titleRow->addStretch(1);
        if (!engine->isLive()) titleRow->addWidget(previewBadge());
        root->addLayout(titleRow);
        root->addWidget(makeCaption(
            "The DNA scan at birth reads this body and picks the brain that fits it."));

        auto* card = glassPanel();
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(18, 16, 18, 16);
        auto* cpu = new QLabel(h.cpuName);
        cpu->setObjectName("bigValue");
        cl->addWidget(cpu);
        cl->addWidget(new QLabel(QString("%1 cores · brain chosen by the DNA scan").arg(h.cores)));
        root->addWidget(card);

        auto* gauges = new QHBoxLayout;
        gauges->setSpacing(18);
        m_ram = new RingGauge("RAM free");
        m_ram->setValue(h.ramFreeGb / std::max(h.ramTotalGb, 0.1));
        gauges->addWidget(m_ram);
        m_disk = new RingGauge("Disk free");
        m_disk->setValue(std::clamp(h.diskFreeGb / 250.0, 0.0, 1.0));
        gauges->addWidget(m_disk);
        m_batt = new RingGauge(h.batteryPercent < 0 ? "No battery" :
                               h.charging ? "Charging" : "On battery");
        if (h.batteryPercent >= 0) m_batt->setValue(h.batteryPercent / 100.0);
        gauges->addWidget(m_batt);
        root->addLayout(gauges);
        root->addStretch(1);
    }
private:
    RingGauge* m_ram;
    RingGauge* m_disk;
    RingGauge* m_batt;
};

// ----------------------------------------------------------------------------
// settings screen
// ----------------------------------------------------------------------------
class SettingsScreen : public QWidget {
public:
    SettingsScreen(heka::HekaEngine* engine) : m_engine(engine) {
        const heka::SettingsInfo s = engine->settings();
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(12);
        root->addWidget(makeTitle("Settings"));
        root->addWidget(makeCaption(
            "Everything here runs locally. No account, no cloud, no key, ever."));

        m_start = addToggle(root, "Start with Windows",
                            "Only with your spoken yes, inside the app.", s.startWithWindows);
        m_tray = addToggle(root, "Minimize to system tray",
                           "The tray is where it waits.", s.minimizeToTray);
        m_sound = addToggle(root, "Sound effects",
                            "The beeps that mark listening.", s.soundEffects);

        auto* card = glassPanel();
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(18, 16, 18, 16);
        cl->addWidget(new QLabel(QString("Theme: %1 (one theme, on purpose)")
                                 .arg(s.theme)));
        cl->addWidget(new QLabel(QString("Version: %1").arg(s.version)));
        cl->addWidget(new QLabel(QString("Data location: %1 (everything lives there)")
                                 .arg(s.dataLocation)));
        root->addWidget(card);
        root->addStretch(1);
    }

private:
    QCheckBox* addToggle(QVBoxLayout* root, const QString& title,
                       const QString& desc, bool checked) {
        auto* card = glassPanel();
        auto* cl = new QHBoxLayout(card);
        cl->setContentsMargins(18, 14, 18, 14);
        auto* col = new QVBoxLayout;
        auto* t = new QLabel(title);
        t->setObjectName("cardTitle");
        col->addWidget(t);
        col->addWidget(new QLabel(desc));
        cl->addLayout(col, 1);
        auto* cb = new QCheckBox;
        cb->setChecked(checked);
        connect(cb, &QCheckBox::toggled, this, [this, title](bool on) {
            const QString key = title == "Start with Windows" ? "autostart"
                              : title == "Minimize to system tray" ? "tray" : "sounds";
            m_engine->setSetting(key, on ? "yes" : "no");
        });
        cl->addWidget(cb);
        root->addWidget(card);
        return cb;
    }
    heka::HekaEngine* m_engine;
    QCheckBox* m_start = nullptr;
    QCheckBox* m_tray = nullptr;
    QCheckBox* m_sound = nullptr;
};

// ----------------------------------------------------------------------------
// about screen
// ----------------------------------------------------------------------------
class AboutScreen : public QWidget {
public:
    AboutScreen() {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(36, 28, 36, 28);
        root->setSpacing(14);
        auto* logo = new QLabel("𓂀");
        logo->setObjectName("aboutLogo");
        logo->setAlignment(Qt::AlignCenter);
        root->addWidget(logo);
        auto* name = new QLabel("HEKA");
        name->setObjectName("heroName");
        name->setAlignment(Qt::AlignCenter);
        root->addWidget(name);
        auto* meaning = new QLabel(
            "In ancient Egypt, heka was the force that turns a spoken word "
            "into reality. Nothing exists until it is named — out loud.");
        meaning->setAlignment(Qt::AlignCenter);
        meaning->setWordWrap(true);
        root->addWidget(meaning);
        root->addWidget(makeCaption(
            "Open-source parts doing the work, all local, all keyless: "
            "llama.cpp (the mind), whisper.cpp (the ears), Piper (the mouths). "
            "The body: C++ and Qt. License: MIT."));
        root->addStretch(2);
    }
};

// ----------------------------------------------------------------------------
// title bar + sidebar + main window
// ----------------------------------------------------------------------------
class TitleBar : public QWidget {
public:
    explicit TitleBar(QWidget* window) : m_window(window) {
        setFixedHeight(44);
        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(14, 0, 4, 0);
        lay->setSpacing(8);

        auto* mark = new QLabel("𓂀");
        mark->setObjectName("titleMark");
        lay->addWidget(mark);
        auto* title = new QLabel("HEKA");
        title->setObjectName("titleText");
        lay->addWidget(title);
        lay->addStretch(1);

        const auto button = [this](const QString& glyph, std::function<void()> fn) {
            auto* b = new QPushButton(glyph);
            b->setObjectName(glyph == "✕" ? "closeButton" : "titleButton");
            b->setFixedSize(34, 28);
            connect(b, &QPushButton::clicked, this, [fn] { fn(); });
            return b;
        };
        lay->addWidget(button("—", [this] { m_window->showMinimized(); }));
        lay->addWidget(button("▢", [this] {
            m_window->isMaximized() ? m_window->showNormal()
                                    : m_window->showMaximized();
        }));
        lay->addWidget(button("✕", [this] { m_window->close(); }));
    }

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && m_window->windowHandle())
            m_window->windowHandle()->startSystemMove();
    }

private:
    QWidget* m_window;
};

class MainWindow : public QWidget {
public:
    MainWindow(heka::HekaEngine* engine) {
        setWindowTitle("HEKA");
        resize(1080, 700);
        setMinimumSize(900, 600);
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground, false);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        root->addWidget(new TitleBar(this));

        auto* body = new QHBoxLayout;
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(0);

        auto* sidebar = new QWidget;
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(210);
        auto* sl = new QVBoxLayout(sidebar);
        sl->setContentsMargins(12, 18, 12, 18);
        sl->setSpacing(4);

        auto* brand = new QLabel("HEKA");
        brand->setObjectName("brand");
        sl->addWidget(brand);
        sl->addSpacing(10);

        m_stack = new QStackedWidget;
        m_stack->addWidget(new HomeScreen(engine));        // 0
        m_stack->addWidget(new BrainScreen(engine));       // 1
        m_stack->addWidget(new VoiceScreen(engine));       // 2
        m_stack->addWidget(new PersonalityScreen(engine)); // 3
        m_stack->addWidget(new LanguagesScreen(engine));   // 4
        m_stack->addWidget(new HardwareScreen(engine));    // 5
        m_stack->addWidget(new SettingsScreen(engine));    // 6
        m_stack->addWidget(new AboutScreen());             // 7

        struct Nav { const char* label; IconPainter icon; };
        const std::vector<Nav> navs = {
            {"Home", iconHome()}, {"Brain", iconBrain()}, {"Voice", iconVoice()},
            {"Personality", iconPersona()}, {"Languages", iconLanguages()},
            {"Hardware", iconHardware()}, {"Settings", iconSettings()},
            {"About Heka", iconEye()},
        };
        for (std::size_t i = 0; i < navs.size(); ++i) {
            auto* b = new QPushButton(QString::fromUtf8(navs[i].label));
            b->setIcon(makeIcon(navs[i].icon));
            b->setObjectName("navButton");
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setIconSize(QSize(18, 18));
            connect(b, &QPushButton::clicked, this, [this, i] { select(int(i)); });
            m_navs.push_back(b);
            sl->addWidget(b);
        }
        sl->addStretch(1);
        auto* local = new QLabel("100% local · no keys");
        local->setObjectName("localBadge");
        sl->addWidget(local);

        body->addWidget(sidebar);
        body->addWidget(m_stack, 1);
        root->addLayout(body, 1);

        select(0);
    }

private:
    // build icons lazily with a helper (QIcon from custom painter)
    static QIcon makeIcon(const IconPainter& painter) {
        QPixmap pm(18, 18);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette::Muted, 1.4));
        painter(p, QRectF(0.5, 0.5, 17, 17));
        return QIcon(pm);
    }

    void select(int index) {
        m_stack->setCurrentIndex(index);
        for (std::size_t i = 0; i < m_navs.size(); ++i)
            m_navs[i]->setChecked(int(i) == index);
    }

public:
    void selectTab(int index) { select(index); }

    QStackedWidget* m_stack;
    std::vector<QPushButton*> m_navs;
};

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("HEKA");
    app.setOrganizationName("Heka");

    QFile qss(":/style/app.qss");
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    }

    heka::MockEngine mock;
    heka::LocalEngine* local = nullptr;
    const QString soul = heka::LocalEngine::findSoulIni();
    heka::HekaEngine* engine = &mock;
    if (!soul.isEmpty()) {
        local = new heka::LocalEngine(QFileInfo(soul).absolutePath());
        engine = local;
    }

    MainWindow window(engine);
    window.show();

    // headless preview mode: HEKA_SCREENSHOT=/path.png [HEKA_TAB=0..7]
    // renders one screen to a PNG and exits - used for documentation.
    const QByteArray shotPath = qgetenv("HEKA_SCREENSHOT");
    if (!shotPath.isEmpty()) {
        bool ok = false;
        const int tab = qEnvironmentVariableIntValue("HEKA_TAB", &ok);
        if (ok && tab >= 0 && tab < 8) window.selectTab(tab);
        QTimer::singleShot(700, [&window, shotPath] {
            window.grab().save(QString::fromLocal8Bit(shotPath));
            QApplication::quit();
        });
    }

    const int code = app.exec();
    delete local;
    return code;
}
