// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QImage>
#include <QKeyEvent>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>
#include <QWheelEvent>
#include <QWidget>
#ifdef ENABLE_DISCORD_RPC
#include <discord_rpc.h>
#endif
#include "citra_qt/mm3d_pad.h"
#include "citra_qt/mm3d_sounds.h"
#include "common/file_util.h"
#include "common/logging/log.h"
#include "core/core.h"
#include "core/hle/service/cfg/cfg.h"
#include "mm3d/diagnostics.h"
#include "mm3d/discord_area.h"
#include "mm3d/player_settings.h"
#include "mm3d/settings_menu.h"

namespace MM3D {

// The window shown before the game: looping video, logo and a text menu (Start Game, Settings,
// Mods, Quit) whose arrow glides to the entry under the mouse.
// Video, logo and font are the player's own files in the theme folder; all are optional.
class StartScreen final : public QWidget {
public:
    StartScreen(Core::System& system_, std::function<void()> start_)
        : system(system_), start(std::move(start_)) {
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        setAttribute(Qt::WA_OpaquePaintEvent);
        LoadLanguage();
        LoadDiscordPreferences();
        LoadVersion();
        LoadFont();
        LoadLogo();
        LoadArrow();
        LoadVideo();
        anim_clock.start();
        auto* timer = new QTimer(this);
        QObject::connect(timer, &QTimer::timeout, this, [this] { Tick(); });
        timer->start(33);
    }
    ~StartScreen() override {
        menu.reset();
        StopDiscord();
    }

    // Plays the closing sound first. Returns true once the window may really close.
    bool RequestQuit() {
        if (quit_ready || (leaving && !quitting))
            return true;
        if (leaving)
            return false;
        menu.reset();
        const int length = std::min(sounds.Play(MenuSounds::Close), 2500);
        if (length <= 0)
            return true;
        quitting = true;
        Leave(length);
        QTimer::singleShot(length, this, [this] {
            quit_ready = true;
            window()->close();
        });
        return false;
    }

    // Called before the game starts: frees the menu, the video and the Discord connection.
    void Shutdown() {
        starting = true;
        menu.reset();
        if (player)
            player->stop();
        ApplyLanguage();
        StopDiscord();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        PaintBackground(painter);
        if (menu) {
            painter.fillRect(rect(), QColor(0, 0, 0, 160));
            painter.drawImage(QPoint(0, 0), menu_image);
            return;
        }
        PaintLogo(painter);
        PaintMenu(painter);
        const double s = Scale();
        QFont font(family);
        font.setPixelSize(std::max(10, int(17 * s)));
        painter.setFont(font);
        painter.setPen(QColor(110, 125, 200));
        painter.drawText(QRectF(0, 0, width() - 48 * s, height() - 24 * s),
                         Qt::AlignRight | Qt::AlignBottom, version);
        if (leaving && fade_length > 0) {
            const double progress = std::min(1.0, double(fade.elapsed()) / fade_length);
            painter.fillRect(rect(), QColor(0, 0, 0, int(255 * progress)));
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (menu) {
            const auto p = Physical(event->position());
            Pointer(p.x(), p.y());
            return;
        }
        if (leaving)
            return;
        const int over = ButtonAt(event->position());
        if (over != hovered) {
            if (hovered >= 0) {
                left_button = hovered;
                left_clock.restart();
            }
            if (over >= 0) {
                selected = over;
                // One sound per entry: coming back within half a second stays silent.
                const bool again = over == sound_button && over == left_button &&
                                   left_clock.isValid() && left_clock.elapsed() < 500;
                if (!again) {
                    sounds.Play(MenuSounds::Move);
                    sound_button = over;
                }
            }
        }
        kb_active = false;
        hovered = over;
        setCursor(over >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (menu) {
            Press(event, true);
            return;
        }
        pressed = !leaving && event->button() == Qt::LeftButton ? ButtonAt(event->position()) : -1;
    }
    void mouseDoubleClickEvent(QMouseEvent* event) override {
        mousePressEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (menu) {
            Press(event, false);
            return;
        }
        if (event->button() == Qt::LeftButton && pressed >= 0 &&
            ButtonAt(event->position()) == pressed)
            Activate(pressed);
        pressed = -1;
    }
    void wheelEvent(QWheelEvent* event) override {
        if (!menu)
            return;
        const auto p = Physical(event->position());
        Scroll(p.x(), p.y(), event->angleDelta().x() / 120.f, event->angleDelta().y() / 120.f);
    }
    void keyPressEvent(QKeyEvent* event) override {
        if (menu) {
            if (!event->isAutoRepeat() &&
                (event->key() == Qt::Key_Escape || event->key() == Qt::Key_F1))
                CloseSettings();
            return;
        }
        switch (event->key()) {
        case Qt::Key_Escape:
            if (!event->isAutoRepeat() && window()->isFullScreen())
                PlayerSettings::fullscreen.store(true);
            break;
        case Qt::Key_Up:
            Step(-1);
            break;
        case Qt::Key_Down:
            Step(1);
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Space:
            if (!event->isAutoRepeat())
                Activate(selected);
            break;
        case Qt::Key_F1:
            if (!event->isAutoRepeat() && !leaving) {
                sounds.Play(MenuSounds::Select);
                OpenSettings();
            }
            break;
        case Qt::Key_F11:
            if (!event->isAutoRepeat())
                PlayerSettings::fullscreen.store(true);
            break;
        default:
            QWidget::keyPressEvent(event);
            return;
        }
        update();
    }

private:
    static QDir ThemeFolder(const char* name) {
        return QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/theme/") +
                    QString::fromLatin1(name));
    }
    static QString FirstFile(const char* folder, const QStringList& patterns) {
        const auto files = ThemeFolder(folder).entryInfoList(patterns, QDir::Files, QDir::Name);
        return files.isEmpty() ? QString{} : files.front().absoluteFilePath();
    }

    // The first line of theme\version.txt replaces the name in the bottom right corner.
    void LoadVersion() {
        version = QStringLiteral("Terminai 1.0");
        QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/theme/version.txt"));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return;
        auto line = QString::fromUtf8(file.readLine(256));
        line.remove(QChar(0xfeff));
        line = line.trimmed();
        if (!line.isEmpty())
            version = line.left(80);
    }

    void LoadFont() {
        family = QStringLiteral("Georgia");
        const auto file = FirstFile("fonts", {QStringLiteral("*.otf"), QStringLiteral("*.ttf")});
        if (file.isEmpty())
            return;
        const int id = QFontDatabase::addApplicationFont(file);
        const auto families = QFontDatabase::applicationFontFamilies(id);
        if (!families.isEmpty())
            family = families.front();
    }

    void LoadLogo() {
        const auto file = FirstFile("logo", {QStringLiteral("*.png"), QStringLiteral("*.webp"),
                                             QStringLiteral("*.jpg"), QStringLiteral("*.jpeg")});
        if (file.isEmpty() || !logo.load(file))
            return;
        logo = logo.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (logo.width() > 1760)
            logo = logo.scaledToWidth(1760, Qt::SmoothTransformation);
        // A soft light halo keeps dark lettering readable on the dark background.
        const int pad = logo.width() / 16;
        QImage halo(logo.width() + pad * 2, logo.height() + pad * 2,
                    QImage::Format_ARGB32_Premultiplied);
        halo.fill(Qt::transparent);
        {
            QImage shape = logo;
            QPainter tint(&shape);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.fillRect(shape.rect(), QColor(0xff, 0xf6, 0xdc));
            tint.end();
            QPainter painter(&halo);
            painter.drawImage(pad, pad, shape);
        }
        const auto small = halo.scaled(halo.width() / 12, halo.height() / 12,
                                       Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        glow = small.scaled(halo.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        rim = logo;
        QPainter tint(&rim);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(rim.rect(), QColor(0xff, 0xf6, 0xdc, 200));
    }

    // The selection arrow: a png whose name contains "arrow" or "triangle", in theme\menu
    // or directly in the theme folder. Without one a small triangle is drawn.
    void LoadArrow() {
        for (const char* folder : {"menu", ""}) {
            const auto files = ThemeFolder(folder).entryInfoList(
                {QStringLiteral("*.png"), QStringLiteral("*.webp")}, QDir::Files, QDir::Name);
            for (const auto& file : files) {
                const auto name = file.completeBaseName();
                if (!name.contains(QStringLiteral("arrow"), Qt::CaseInsensitive) &&
                    !name.contains(QStringLiteral("triangle"), Qt::CaseInsensitive))
                    continue;
                if (arrow.load(file.absoluteFilePath())) {
                    arrow = arrow.convertToFormat(QImage::Format_ARGB32_Premultiplied);
                    return;
                }
            }
        }
    }

    void LoadVideo() {
        const auto file =
            FirstFile("video", {QStringLiteral("*.mp4"), QStringLiteral("*.m4v"),
                                QStringLiteral("*.mov"), QStringLiteral("*.wmv")});
        if (file.isEmpty())
            return;
        player = new QMediaPlayer(this);
        auto* sink = new QVideoSink(this);
        // No audio output is attached, so the video is silent.
        player->setVideoOutput(sink);
        QObject::connect(sink, &QVideoSink::videoFrameChanged, this,
                         [this](const QVideoFrame& next) {
                             if (starting || (since_frame.isValid() && since_frame.elapsed() < 30))
                                 return;
                             const QImage image = next.toImage();
                             if (image.isNull())
                                 return;
                             frame = image;
                             since_frame.restart();
                             update();
                         });
        QObject::connect(player, &QMediaPlayer::errorOccurred, this,
                         [](QMediaPlayer::Error, const QString& message) {
                             LOG_WARNING(Frontend, "Start screen video: {}", message.toStdString());
                         });
        player->setLoops(QMediaPlayer::Infinite);
        player->setSource(QUrl::fromLocalFile(file));
        player->play();
    }

    double Scale() const {
        return std::min(width() / 1536.0, height() / 863.0);
    }
    static constexpr const char* Labels[] = {"Start Game", "Settings", "Mods", "Quit"};
    QFont MenuFont() const {
        QFont font(family);
        font.setPixelSize(std::max(10, int(30 * Scale())));
        return font;
    }
    // The text of one entry, right aligned below the logo.
    QRectF EntryRect(int index) const {
        const double s = Scale();
        const QFontMetricsF metrics(MenuFont());
        const double text = metrics.horizontalAdvance(QString::fromLatin1(Labels[index]));
        const double right = width() - 56 * s;
        const double middle = height() / 2.0 + (58 + index * 52) * s;
        return QRectF(right - text, middle - 22 * s, text, 44 * s);
    }
    int ButtonAt(const QPointF& point) const {
        const double s = Scale();
        for (int i = 0; i < Buttons; ++i)
            if (EntryRect(i).adjusted(-60 * s, -4 * s, 30 * s, 4 * s).contains(point))
                return i;
        return -1;
    }
    QSizeF ArrowSize() const {
        const double height_ = 22 * Scale();
        const double ratio = arrow.isNull() ? 0.55 : double(arrow.width()) / arrow.height();
        return QSizeF(height_ * ratio, height_);
    }
    QPointF ArrowTarget(int index) const {
        const QRectF r = EntryRect(index);
        const QSizeF size = ArrowSize();
        return QPointF(r.left() - 14 * Scale() - size.width(), r.center().y() - size.height() / 2);
    }
    // Moves the arrow and the highlights a little closer to where they belong.
    bool AnimateMenu() {
        const double dt = std::clamp(anim_clock.restart() / 1000.0, 0.0, 0.1);
        const bool active = !leaving && (hovered >= 0 || kb_active);
        bool moving = false;
        const auto approach = [&](double& value, double target, double rate) {
            double next = value + (target - value) * (1 - std::exp(-rate * dt));
            if (std::abs(target - next) < 0.003)
                next = target;
            moving |= next != value;
            value = next;
        };
        const QPointF target = ArrowTarget(selected);
        // A hidden arrow appears right at its entry instead of flying in from elsewhere.
        if (active && arrow_alpha < 0.02) {
            arrow_x = target.x();
            arrow_y = target.y();
        }
        approach(arrow_alpha, active ? 1.0 : 0.0, 14);
        if (active) {
            approach(arrow_x, target.x(), 18);
            approach(arrow_y, target.y(), 18);
        }
        for (int i = 0; i < Buttons; ++i)
            approach(highlight[i], active && selected == i ? 1.0 : 0.0, 14);
        return moving;
    }

    void PaintBackground(QPainter& painter) {
        painter.fillRect(rect(), Qt::black);
        if (!frame.isNull()) {
            // Cover the window with the video's centre moved left of the buttons.
            const double ratio = double(frame.width()) / frame.height();
            const double h = height(), w = std::max<double>(width() * .8, h * ratio);
            const double video_height = w / ratio;
            painter.drawImage(QRectF(width() * 370.0 / 1280.0 - w / 2, (h - video_height) / 2, w,
                                     video_height),
                              frame);
            return;
        }
        QRadialGradient gradient(width() * .3, height() * .5, width() * .6);
        gradient.setColorAt(0, QColor(0x19, 0x1f, 0x44));
        gradient.setColorAt(1, QColor(0, 0, 0));
        painter.fillRect(rect(), gradient);
    }

    void PaintLogo(QPainter& painter) {
        if (logo.isNull())
            return;
        const double s = Scale();
        const QSizeF box(300 * s, 180 * s);
        const QSizeF size = QSizeF(logo.size()).scaled(box, Qt::KeepAspectRatio);
        const QRectF target(width() - 48 * s - size.width(), 40 * s, size.width(), size.height());
        const double pad = size.width() / 16;
        painter.drawImage(target.adjusted(-pad, -pad, pad, pad), glow);
        for (const QPointF& offset :
             {QPointF(-2, 0), QPointF(2, 0), QPointF(0, -2), QPointF(0, 2)})
            painter.drawImage(target.translated(offset * s), rim);
        painter.drawImage(target, logo);
    }

    static double GlowPad(double s) {
        return 14 * s;
    }
    // A soft blue glow of the entry's text, made once per size: the text is drawn small and
    // stretched back with smooth filtering. The sharp text itself is drawn on top, untouched.
    const QImage& Glow(int index, const QFont& font, const QString& label, double ratio) {
        const double s = Scale();
        const QSize key(int(s * 1000), int(ratio * 100));
        auto& cache = glow_cache[index];
        if (!cache.isNull() && glow_key[index] == key)
            return cache;
        const QFontMetricsF metrics(font);
        const double pad = GlowPad(s);
        const QSizeF logical(metrics.horizontalAdvance(label) + 2 * pad, metrics.height() + 2 * pad);
        const QSize device(int(std::ceil(logical.width() * ratio)), int(std::ceil(logical.height() * ratio)));
        QImage text(device, QImage::Format_ARGB32_Premultiplied);
        text.fill(Qt::transparent);
        {
            QPainter p(&text);
            p.setRenderHint(QPainter::TextAntialiasing);
            p.scale(ratio, ratio);
            p.setFont(font);
            p.setPen(QColor(120, 160, 255));
            p.drawText(QPointF(pad, pad + metrics.ascent()), label);
        }
        const QSize small(std::max(1, device.width() / 6), std::max(1, device.height() / 6));
        QImage soft = text.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                          .scaled(device, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        // The blur is weak where the text is thin; boost it a little.
        QImage glow(device, QImage::Format_ARGB32_Premultiplied);
        glow.fill(Qt::transparent);
        {
            QPainter p(&glow);
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            p.drawImage(0, 0, soft);
            p.drawImage(0, 0, soft);
        }
        glow.setDevicePixelRatio(ratio);
        glow_key[index] = key;
        cache = std::move(glow);
        return cache;
    }
    void PaintMenu(QPainter& painter) {
        const double s = Scale();
        const QFont font = MenuFont();
        const QFontMetricsF metrics(font);
        painter.setFont(font);
        for (int i = 0; i < Buttons; ++i) {
            const QRectF r = EntryRect(i);
            const QString label = QString::fromLatin1(Labels[i]);
            const double h = std::clamp(highlight[i], 0.0, 1.0);
            // The caps, not the line, sit on the middle of the entry. The origin lies on whole
            // device pixels, otherwise the text is resampled and looks soft.
            const double ratio = devicePixelRatioF();
            const QPointF origin(std::round(r.left() * ratio) / ratio,
                                 std::round((r.center().y() + metrics.capHeight() / 2) * ratio) / ratio);
            if (h > 0.02) {
                const QImage& glow = Glow(i, font, label, ratio);
                painter.setOpacity(0.85 * h);
                painter.drawImage(origin - QPointF(GlowPad(s), GlowPad(s) + metrics.ascent()) , glow);
                painter.setOpacity(1.0);
            }
            const auto mix = [h](int from, int to) { return int(from + (to - from) * h); };
            painter.setPen(QColor(mix(150, 255), mix(160, 246), mix(200, 215)));
            painter.drawText(origin, label);
        }
        if (arrow_alpha > 0.01) {
            const QRectF target(QPointF(arrow_x, arrow_y), ArrowSize());
            painter.setOpacity(arrow_alpha);
            if (!arrow.isNull()) {
                painter.drawImage(target, arrow);
            } else {
                const QPointF triangle[] = {target.topLeft(),
                                            QPointF(target.right(), target.center().y()),
                                            target.bottomLeft()};
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(255, 246, 215));
                painter.drawPolygon(triangle, 3);
            }
            painter.setOpacity(1.0);
        }
    }

    QPointF Physical(const QPointF& point) const {
        return point * devicePixelRatioF();
    }
    void Press(QMouseEvent* event, bool down) {
        const int button = event->button() == Qt::LeftButton    ? 0
                           : event->button() == Qt::RightButton ? 1
                                                                : -1;
        if (button < 0)
            return;
        const auto p = Physical(event->position());
        Pointer(p.x(), p.y(), button, down);
    }

    void Step(int direction) {
        if (leaving)
            return;
        // The first key press only shows the arrow at the current entry.
        const bool shown = kb_active || hovered >= 0;
        kb_active = true;
        if (!shown) {
            sounds.Play(MenuSounds::Move);
            update();
            return;
        }
        const int next = std::clamp(selected + direction, 0, Buttons - 1);
        if (next != selected)
            sounds.Play(MenuSounds::Move);
        selected = next;
        update();
    }
    void Leave(int length) {
        leaving = true;
        fade_length = length;
        fade.restart();
        update();
    }
    void Activate(int index) {
        if (starting || leaving)
            return;
        if (index == 1 || index == 2) {
            sounds.Play(MenuSounds::Select);
            OpenSettings(index == 2);
            return;
        }
        if (index == 3) {
            // The close event plays the sound, as for the window's own close button.
            window()->close();
            return;
        }
        const int length = std::min(sounds.Play(MenuSounds::Bell), 2500);
        Leave(length);
        // Leave this event handler before the window is replaced by the game.
        QTimer::singleShot(length, this, [this] {
            Shutdown();
            const auto callback = start;
            callback();
        });
    }
    void OpenSettings(bool mods = false) {
        if (menu || starting || leaving)
            return;
        setCursor(Qt::ArrowCursor);
        try {
            menu = std::make_unique<SettingsMenu>();
            if (mods)
                menu->ShowMods();
        } catch (const std::exception& error) {
            LOG_ERROR(Frontend, "Unable to open the settings menu: {}", error.what());
            return;
        }
        RenderMenu();
        menu->TakeEvents();
    }
    void CloseSettings() {
        menu.reset();
        pressed = -1;
        hovered = -1;
        kb_active = false;
        sounds.Play(MenuSounds::Back);
        update();
    }
    void PollPad() {
        const unsigned raw = pad.Read();
        const unsigned changed = raw ^ pad_held;
        pad_held = raw;
        if (!window()->isActiveWindow() || leaving)
            return;
        if (!menu) {
            const unsigned down = changed & raw;
            if (down & Pad::Up)
                Step(-1);
            if (down & Pad::Down)
                Step(1);
            if (down & Pad::Accept)
                Activate(selected);
            return;
        }
        static constexpr std::pair<unsigned, MenuKey> keys[] = {
            {Pad::Up, MenuKey::Up},       {Pad::Down, MenuKey::Down},
            {Pad::Left, MenuKey::Left},   {Pad::Right, MenuKey::Right},
            {Pad::Accept, MenuKey::Accept}, {Pad::Cancel, MenuKey::Cancel},
            {Pad::Previous, MenuKey::Previous}, {Pad::Next, MenuKey::Next}};
        for (const auto& [bit, key] : keys) {
            if ((changed & bit) && !menu->Gamepad(key, raw & bit)) {
                CloseSettings();
                return;
            }
        }
    }
    void RenderMenu() {
        const double ratio = devicePixelRatioF();
        const QSize wanted(int(width() * ratio), int(height() * ratio));
        if (wanted.isEmpty())
            return;
        if (menu_image.size() != wanted)
            menu_image = QImage(wanted, QImage::Format_ARGB32_Premultiplied);
        menu_image.setDevicePixelRatio(ratio);
        const bool open = menu->Render(reinterpret_cast<std::uint32_t*>(menu_image.bits()),
                                       wanted.width(), wanted.height());
        const unsigned events = menu->TakeEvents();
        if (!open) {
            CloseSettings();
            return;
        }
        if (events & MenuBack)
            sounds.Play(MenuSounds::Back);
        else if (events & MenuSelected)
            sounds.Play(MenuSounds::Select);
        else if (events & MenuMoved)
            sounds.Play(MenuSounds::Move);
        update();
    }

    void Tick() {
        if (starting)
            return;
        PollPad();
        if (leaving) {
            update();
            return;
        }
        ApplyLanguage();
        if (menu)
            RenderMenu();
        else if (AnimateMenu())
            update();
        UpdateDiscord();
    }

    void LoadLanguage() {
        const auto config = Service::CFG::GetModule(system);
        PlayerSettings::game_language.store(config->GetSystemLanguage());
        PlayerSettings::game_language_status.store(0);
    }
    // The settings menu only queues the choice; without a game it is applied here.
    void ApplyLanguage() {
        const int requested = PlayerSettings::set_game_language.exchange(-1);
        if (!PlayerSettings::SupportedLanguage(requested))
            return;
        const auto config = Service::CFG::GetModule(system);
        config->SetSystemLanguage(static_cast<Service::CFG::SystemLanguage>(requested));
        const bool saved = config->GetSystemLanguage() == requested &&
                           config->UpdateConfigNANDSavegame().IsSuccess();
        PlayerSettings::game_language_status.store(saved ? 2 : 3);
        PlayerSettings::game_language.store(config->GetSystemLanguage());
    }

    void UpdateDiscord() {
#ifdef ENABLE_DISCORD_RPC
        if (!DiscordArea::enabled.load()) {
            StopDiscord();
            return;
        }
        const int shown = DiscordArea::show_area.load() ? 1 : 0;
        if (discord == shown)
            return;
        if (discord < 0) {
            DiscordEventHandlers handlers{};
            Discord_Initialize("1578857474952397030", &handlers, 0, nullptr);
        }
        discord = shown;
        DiscordRichPresence presence{};
        presence.details = shown ? "Im Hauptmenü" : "Rettet Termina";
        presence.largeImageKey = "logo";
        presence.largeImageText = "Terminai";
        Discord_UpdatePresence(&presence);
#endif
    }
    void StopDiscord() {
#ifdef ENABLE_DISCORD_RPC
        if (discord >= 0) {
            Discord_ClearPresence();
            Discord_Shutdown();
        }
#endif
        discord = -1;
    }

    static constexpr int Buttons = 4;

    Core::System& system;
    std::function<void()> start;
    MenuSounds sounds;
    Pad pad;
    std::unique_ptr<SettingsMenu> menu;
    QImage menu_image, frame, logo, glow, rim, arrow;
    QMediaPlayer* player{};
    QElapsedTimer since_frame;
    QString family;
    QString version;
    QElapsedTimer fade, anim_clock, left_clock;
    std::array<double, 4> highlight{};
    std::array<QImage, 4> glow_cache{};
    std::array<QSize, 4> glow_key{};
    double arrow_x{0}, arrow_y{0}, arrow_alpha{0};
    int selected{0}, pressed{-1}, discord{-1}, hovered{-1}, fade_length{0};
    int sound_button{-1}, left_button{-1};
    bool kb_active{false};
    unsigned pad_held{~0u};
    bool starting{false}, leaving{false}, quitting{false}, quit_ready{false};
};

} // namespace MM3D
