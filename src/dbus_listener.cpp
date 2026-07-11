#include "dbus_listener.h"
#include <QDBusConnection>
#include <QDBusError>
#include <iostream>
#include <utility>
#include "action_manager.h"
#include "qobjectdefs.h"
#include "qstring.h"


DBusListener::DBusListener(std::shared_ptr<ActionManager> actionManager)
    : actionManager(std::move(actionManager)), running(false) {}

DBusListener::~DBusListener() {
    stop();
}

bool DBusListener::initialize(const std::string& configPath) {
    if (QDBusConnection bus = QDBusConnection::sessionBus(); !bus.isConnected()) {
        std::cerr << "Failed to connect to session D-Bus" << '\n';
        return false;
    }

    if (!actionManager->loadActions(configPath)) {
        std::cerr << "Failed to load action configuration" << '\n';
        return false;
    }

    std::cout << "D-Bus listener initialized successfully" << '\n';
    return true;
}

bool DBusListener::start() {
    QDBusConnection bus = QDBusConnection::sessionBus();

    if (!bus.registerService("com.kisekinopureya.FocusFlow")) {
        std::cerr << "Failed to own D-Bus name: "
                  << bus.lastError().message().toStdString() << '\n';
        return false;
    }

    if (!bus.registerObject(
            "/com/kisekinopureya/FocusFlow",
            this,
            QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals)) {
        std::cerr << "Failed to register D-Bus object: "
                  << bus.lastError().message().toStdString() << '\n';
        bus.unregisterService("com.kisekinopureya.FocusFlow");
        return false;
    }

    running = true;

    std::cout << "D-Bus service started" << '\n';
    return true;
}

void DBusListener::stop() {
    if (!running) {
        return;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterObject("/com/kisekinopureya/FocusFlow");
    bus.unregisterService("com.kisekinopureya.FocusFlow");
    running = false;
}

QString DBusListener::resolveActionName(const WindowInfo& windowInfo) const {
    const std::string resolvedAction = actionManager->resolveWindowAction(
        windowInfo.windowClass.toStdString(),
        windowInfo.windowTitle.toStdString(),
        windowInfo.windowId.toStdString());
    return QString::fromStdString(resolvedAction);
}

void DBusListener::UpdateActiveWindow(const QString& windowClass,
                                      const QString& windowTitle,
                                      const QString& windowId) {
    if (windowClass == activeWindow.windowClass &&
        windowTitle == activeWindow.windowTitle &&
        windowId == activeWindow.windowId) {
        return;
    }

    activeWindow.windowClass = windowClass;
    activeWindow.windowTitle = windowTitle;
    activeWindow.windowId = windowId;

    emit ActiveWindowChanged(windowClass, windowTitle, windowId);

    const QString actionName = resolveActionName(WindowInfo{
            .windowClass = windowClass,
            .windowTitle = windowTitle,
            .windowId = windowId
        });
    if (actionName.isEmpty()) {
        if (!activeActionName.isEmpty()) {
            actionManager->executeEndActions(activeActionName.toStdString());
            activeActionName.clear();
        }
        return;
    }

    if (!activeActionName.isEmpty() && activeActionName != actionName) {
        actionManager->executeEndActions(activeActionName.toStdString());
    }

    if (activeActionName != actionName) {
        actionManager->executeStartActions(actionName.toStdString());
        activeActionName = actionName;
    }
}

WindowInfo DBusListener::GetActiveWindow() const {
    return WindowInfo {
        activeWindow.windowClass,
        activeWindow.windowTitle,
        activeWindow.windowId
    };
}
