#include "osd.h"

#include <QCoreApplication>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QScreen>
#include <QWindow>
#include <qapplicationstatic.h>

#ifdef HEADROOM_HAVE_LAYERSHELLQT
#include <LayerShellQt/Window>
#endif

#include "packageformat.h"

using namespace Qt::Literals::StringLiterals;

Q_APPLICATION_STATIC(Osd, s_osd, QCoreApplication::instance())

Osd::Osd(QObject *parent)
    : QObject(parent)
{
}

Osd *Osd::instance()
{
    return s_osd;
}

void Osd::setEngine(QQmlEngine *engine)
{
    m_engine = engine;
}

void Osd::show(const QString &iconName, const QString &text, int percent)
{
    if (PackageFormat::isFlatpak())
        instance()->showOwn(iconName, text, percent);
    else
        instance()->showPlasma(iconName, text, percent);
}

void Osd::showPlasma(const QString &iconName, const QString &text, int percent)
{
    auto showText = [iconName, text]() {
        auto message = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/org/kde/osdService"_s, u"org.kde.osdService"_s, u"showText"_s);
        message << iconName << text;
        QDBusConnection::sessionBus().asyncCall(message);
    };
    if (percent < 0) {
        showText();
        return;
    }

    // Plasma's media player volume popup: a bar with a label and an icon
    auto message = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/org/kde/osdService"_s, u"org.kde.osdService"_s, u"mediaPlayerVolumeChanged"_s);
    message << percent << text << iconName;
    auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [showText](QDBusPendingCallWatcher *watcher) {
        watcher->deleteLater();
        // Older or newer Plasma without it: just the text
        if (watcher->isError())
            showText();
    });
}

QWindow *Osd::ownWindow()
{
    if (m_window || !m_engine)
        return m_window;

    const bool wayland = QGuiApplication::platformName().startsWith("wayland"_L1);
#ifdef HEADROOM_HAVE_LAYERSHELLQT
    // GNOME has no layer-shell: a plain window there would be a stray window in the
    // middle of the screen, so it gets no on-screen display (as before, without Plasma)
    if (wayland && qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("GNOME"_L1, Qt::CaseInsensitive))
        return nullptr;
#else
    // Wayland can't place a window without layer-shell
    if (wayland)
        return nullptr;
#endif

    QQmlComponent component(m_engine, u"io.github.headroom"_s, u"OsdWindow"_s);
    auto window = qobject_cast<QWindow *>(component.create());
    if (!window) {
        qWarning() << "On-screen display:" << component.errorString();
        return nullptr;
    }
    // QWindow::setParent takes a window; this only ties its lifetime to the Osd
    static_cast<QObject *>(window)->setParent(this);

#ifdef HEADROOM_HAVE_LAYERSHELLQT
    if (wayland) {
        // Above everything at the bottom of the screen, like Plasma's, never taking focus
        auto layer = LayerShellQt::Window::get(window);
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setAnchors(LayerShellQt::Window::AnchorBottom);
        layer->setMargins(QMargins(0, 0, 0, 96));
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        layer->setScope(u"headroom-osd"_s);
    }
#endif
    m_window = window;
    return m_window;
}

void Osd::showOwn(const QString &iconName, const QString &text, int percent)
{
    auto window = ownWindow();
    if (!window)
        return;
    QMetaObject::invokeMethod(window, "show", Q_ARG(QString, iconName), Q_ARG(QString, text), Q_ARG(int, percent));

    // X11: place it ourselves, near the bottom of the screen with the mouse
    if (!QGuiApplication::platformName().startsWith("wayland"_L1)) {
        QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        const QRect area = screen->availableGeometry();
        window->setPosition(area.center().x() - window->width() / 2, area.bottom() - window->height() - 96);
    }
}
