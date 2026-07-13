#pragma once

#include <QObject>
#include <QString>
#include <memory>
#include <string>
#include "qtmetamacros.h"
class ActionManager;

struct WindowInfo {
    QString windowClass;
    QString windowTitle;
    QString windowId;
};

class DBusListener final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.kisekinopureya.FocusFlow")

public:
    explicit DBusListener(std::shared_ptr<ActionManager> actionManager);
    ~DBusListener() override;

    [[nodiscard]] bool initialize(const std::string& configPath);
    bool start();
    void stop();
    WindowInfo GetActiveWindow() const;

// NOLINTBEGIN(readability-redundant-access-specifiers)
public slots:
    void UpdateActiveWindow(const QString& windowClass,
                            const QString& windowTitle,
                            const QString& windowId);

signals:
    void ActiveWindowChanged(const QString &windowClass,
                         const QString &windowTitle,
                         const QString &windowId);
private:
    QString resolveActionName(const WindowInfo& windowInfo) const;

    std::shared_ptr<ActionManager> actionManager;
    bool running;
    WindowInfo activeWindow;
    QString activeActionName;
};
// NOLINTEND(readability-redundant-access-specifiers)
