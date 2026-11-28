#pragma once

#include <QMenu>
#include <QSystemTrayIcon>

class QIcon;
class QWindow;

namespace framedoubler::ui {

class QmlPlayerBridge;

class TrayMenu {
public:
    TrayMenu(QWindow& window, QmlPlayerBridge& bridge, const QIcon& icon);
    void showWindow();
    void showMenu(const QPoint& position);

private:
    QWindow& window_;
    Qt::WindowStates restoreStates_;
    QMenu menu_;
    QSystemTrayIcon tray_;
};

} // namespace framedoubler::ui
