#pragma once

#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QWidget>
#include <memory>
#include <vector>
#include "action_manager.h"
#include "dbus_listener.h"

class DBusListener;

class ActionsTabPanel : public QWidget {
    Q_OBJECT

public:
    explicit ActionsTabPanel(std::shared_ptr<ActionManager> actionManager, DBusListener* dbusListener, QWidget* parent = nullptr);

    void setActions(const std::vector<Action>& actions);
    void setActiveWindowInfo(const WindowInfo& windowInfo);
    int selectedActionIndex() const;

signals:
    void addActionRequested();
    void editActionRequested();
    void deleteActionRequested();
    void saveRequested();
    void loadRequested();
    void refreshActiveWindowRequested();

private:
    void setupUI();

    std::shared_ptr<ActionManager> actionManager;
    DBusListener* dbusListener;
    QListWidget* actionListWidget;
    QLabel* activeWindowClassValueLabel;
    QLabel* activeWindowTitleValueLabel;
    QLabel* activeWindowIdValueLabel;
    QPushButton* refreshActiveWindowButton;
    QPushButton* addButton;
    QPushButton* editButton;
    QPushButton* deleteButton;
    QPushButton* saveButton;
    QPushButton* loadButton;
};
