#pragma once

#include <QAction>
#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QTabWidget>
#include <QTimer>
#include <memory>
#include "action_manager.h"
#include "actions_config_panel.h"
#include "mappings_config_widget.h"

class DBusListener;
class QCloseEvent;
class QEvent;
class QMenu;

class FocusFlowMainWindow : public QMainWindow {
    Q_OBJECT

public:
    FocusFlowMainWindow(std::shared_ptr<ActionManager> actionManager, DBusListener* dbusListener, QWidget* parent = nullptr);
    ~FocusFlowMainWindow() override = default;

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void onAddAction();
    void onEditAction();
    void onDeleteAction();
    void onSave();
    void onLoad();
    void refreshActiveWindowInfo();
    void onDaemonActiveWindowChanged(const QString &windowClass,
                         const QString &windowTitle,
                         const QString &windowId);
    void onTrayIconActivated(QSystemTrayIcon::ActivationReason reason);
    void showFromTray();
    void hideToTray();
    void quitApplication();
    void setupUI();
    void setupTrayIcon();
    void loadActionList();
    void updateActiveWindowDisplay(const WindowInfo& windowInfo);
    std::string defaultConfigPath() const;

    std::shared_ptr<ActionManager> actionManager;
    DBusListener* dbusListener;
    QTabWidget* tabWidget;
    ActionsTabPanel* actionsConfigPanel;
    QTimer* activeWindowRefreshTimer;
    QSystemTrayIcon* trayIcon;
    QMenu* trayMenu;
    QAction* showAction;
    QAction* hideAction;
    QAction* quitAction;
    MappingsTabPanel* mappingsConfigWidget;
    bool trayHintShown;
    bool quitting;
};
