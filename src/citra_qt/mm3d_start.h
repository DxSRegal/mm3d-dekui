// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <memory>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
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

// The window shown before the game: looping video, logo, Start Game, Settings and Quit.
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
        LoadVideo();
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
        static constexpr const char* labels[] = {"Start Game", "Settings", "Mods", "Quit"};
        for (int i = 0; i < Buttons; ++i)
            PaintButton(painter, ButtonRect(i), QString::fromLatin1(labels[i]), selected == i);
        const double s = Scale();
        QFont font(family);
        font.setPixelSize(std::max(10, int(16 * s)));
        painter.setFont(font);
        painter.setPen(QColor(0x8f, 0x9a, 0xc8));
        painter.drawText(QRectF(0, 0, width() - 40 * s, height() - 24 * s),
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
        if (over >= 0 && over != hovered) {
            selected = over;
            sounds.Play(MenuSounds::Move);
        }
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
        return std::min(width() / 1280.0, height() / 720.0);
    }
    QRectF ButtonRect(int index) const {
        const double s = Scale();
        const double top = height() / 2.0 + (14 + index * 70) * s;
        return QRectF(width() - (96 + 320) * s, top, 320 * s, 58 * s);
    }
    int ButtonAt(const QPointF& point) const {
        for (int i = 0; i < Buttons; ++i)
            if (ButtonRect(i).contains(point))
                return i;
        return -1;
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
        const double s = Scale();
        const QRectF box(width() - (44 + 440) * s, height() / 2.0 - 314 * s, 440 * s, 261 * s);
        if (!logo.isNull()) {
            const QSizeF size = QSizeF(logo.size()).scaled(box.size(), Qt::KeepAspectRatio);
            const QRectF target(box.center().x() - size.width() / 2,
                                box.center().y() - size.height() / 2, size.width(), size.height());
            const double pad = size.width() / 16;
            painter.drawImage(target.adjusted(-pad, -pad, pad, pad), glow);
            for (const QPointF& offset :
                 {QPointF(-2, 0), QPointF(2, 0), QPointF(0, -2), QPointF(0, 2)})
                painter.drawImage(target.translated(offset * s), rim);
            painter.drawImage(target, logo);
        }
        const double centre = width() - 264 * s, y = height() / 2.0 - 15 * s;
        painter.setPen(QPen(QColor(0x6f, 0x86, 0xe8), 1.5 * s));
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(QPointF(centre - 120 * s, y), QPointF(centre - 24 * s, y));
        painter.drawLine(QPointF(centre + 24 * s, y), QPointF(centre + 120 * s, y));
        const QPointF diamond[] = {{centre, y - 8 * s},
                                   {centre + 8 * s, y},
                                   {centre, y + 8 * s},
                                   {centre - 8 * s, y}};
        painter.drawPolygon(diamond, 4);
    }

    void PaintButton(QPainter& painter, const QRectF& r, const QString& label, bool active) {
        const double s = Scale(), cut = 26 * s;
        QPainterPath path;
        path.moveTo(r.left(), r.center().y());
        path.lineTo(r.left() + cut, r.top());
        path.lineTo(r.right() - cut, r.top());
        path.lineTo(r.right(), r.center().y());
        path.lineTo(r.right() - cut, r.bottom());
        path.lineTo(r.left() + cut, r.bottom());
        path.closeSubpath();
        const QColor border = active ? QColor(0xff, 0x6a, 0x2a) : QColor(0x2b, 0x3f, 0x9e);
        painter.setBrush(Qt::NoBrush);
        if (active) {
            for (const int width_ : {16, 10, 6}) {
                painter.setPen(QPen(QColor(0xff, 0x6a, 0x2a, 34), width_ * s));
                painter.drawPath(path);
            }
        }
        QLinearGradient fill(r.topLeft(), r.bottomLeft());
        fill.setColorAt(0, active ? QColor(0x8e, 0x15, 0x26) : QColor(0x11, 0x16, 0x36));
        fill.setColorAt(1, active ? QColor(0x2c, 0x06, 0x10) : QColor(0x05, 0x06, 0x0f));
        painter.setBrush(fill);
        painter.setPen(QPen(border, 2 * s));
        painter.drawPath(path);
        painter.setPen(Qt::NoPen);
        painter.setBrush(active ? QColor(0xff, 0xb2, 0x3e) : QColor(0x4f, 0xd8, 0xd0));
        for (const double x : {r.left() + 36 * s, r.right() - 36 * s}) {
            const double y = r.center().y(), d = 7 * s;
            const QPointF gem[] = {{x, y - d}, {x + d, y}, {x, y + d}, {x - d, y}};
            painter.drawPolygon(gem, 4);
        }
        QFont font(family);
        font.setPixelSize(std::max(10, int(26 * s)));
        font.setLetterSpacing(QFont::AbsoluteSpacing, 2 * s);
        painter.setFont(font);
        painter.setPen(active ? QColor(0xff, 0xe9, 0xb8) : QColor(0xb9, 0xc6, 0xff));
        painter.drawText(r, Qt::AlignCenter, label);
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
    QImage menu_image, frame, logo, glow, rim;
    QMediaPlayer* player{};
    QElapsedTimer since_frame;
    QString family;
    QString version;
    QElapsedTimer fade;
    int selected{0}, pressed{-1}, discord{-1}, hovered{-1}, fade_length{0};
    unsigned pad_held{~0u};
    bool starting{false}, leaving{false}, quitting{false}, quit_ready{false};
};

} // namespace MM3D
