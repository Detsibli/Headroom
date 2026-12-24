#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class QQmlEngine;
class QWindow;

/**
 * On-screen messages: the Game/Chat balance while the wheel turns, and profile
 * names. Plasma shows them where Headroom can reach it; a Flatpak, which may
 * not talk to Plasma's shell, draws its own (OsdWindow.qml).
 */
class Osd : public QObject
{
    Q_OBJECT

public:
    explicit Osd(QObject *parent = nullptr);
    static Osd *instance();

    // The engine the Flatpak's own window is made with
    void setEngine(QQmlEngine *engine);

    // percent: 0-100 shows a bar, -1 none
    static void show(const QString &iconName, const QString &text, int percent = -1);

private:

    void showPlasma(const QString &iconName, const QString &text, int percent);
    void showOwn(const QString &iconName, const QString &text, int percent);
    QWindow *ownWindow();

    QPointer<QQmlEngine> m_engine;
    QPointer<QWindow> m_window;
};
