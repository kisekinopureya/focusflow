#include "focusflow_window.h"
#include <QApplication>
#include <QCloseEvent>
#include <QDialog>
#include <QDir>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QTimer>
#include <QVBoxLayout>
#include <utility>
#include "dbus_listener.h"
#include <iostream>

FocusFlowMainWindow::FocusFlowMainWindow(std::shared_ptr<ActionManager> actionManager, DBusListener* dbusListener, QWidget* parent)
    : QMainWindow(parent),
      actionManager(std::move(actionManager)),
      dbusListener(dbusListener),
      tabWidget(nullptr),
      actionsConfigPanel(nullptr),
      activeWindowRefreshTimer(new QTimer(this)),
      trayIcon(nullptr),
      trayMenu(nullptr),
      showAction(nullptr),
      hideAction(nullptr),
      quitAction(nullptr),
      mappingsConfigWidget(nullptr),
      quitting(false) {
    setWindowTitle("FocusFlow");
    setGeometry(100, 100, 600, 500);
    setWindowIcon(QIcon(":/icons/focusflow.svg"));

    setupUI();
    setupTrayIcon();

    if (this->actionManager->getConfigPath().empty()) {
        if (!this->actionManager->loadActions(defaultConfigPath())) {
            QMessageBox::warning(this, "Warning", "Could not load existing configuration.\nStarting with empty configuration.");
        }
    }
    loadActionList();

    if (dbusListener != nullptr) {
        connect(dbusListener, &DBusListener::ActiveWindowChanged,
                this, &FocusFlowMainWindow::onDaemonActiveWindowChanged);
    }

    connect(activeWindowRefreshTimer, &QTimer::timeout,
            this, &FocusFlowMainWindow::refreshActiveWindowInfo);
    activeWindowRefreshTimer->start(1000);

    refreshActiveWindowInfo();
}

void FocusFlowMainWindow::setupUI() {
    QWidget* centralWidget = new QWidget(this);
    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);

    QLabel* titleLabel = new QLabel("Configure FocusFlow", this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(14);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    mainLayout->addWidget(titleLabel);

    tabWidget = new QTabWidget(this);

    actionsConfigPanel = new ActionsTabPanel(actionManager, dbusListener, this);
    connect(actionsConfigPanel, &ActionsTabPanel::addActionRequested, this, &FocusFlowMainWindow::onAddAction);
    connect(actionsConfigPanel, &ActionsTabPanel::editActionRequested, this, &FocusFlowMainWindow::onEditAction);
    connect(actionsConfigPanel, &ActionsTabPanel::deleteActionRequested, this, &FocusFlowMainWindow::onDeleteAction);
    connect(actionsConfigPanel, &ActionsTabPanel::saveRequested, this, &FocusFlowMainWindow::onSave);
    connect(actionsConfigPanel, &ActionsTabPanel::loadRequested, this, &FocusFlowMainWindow::onLoad);
    connect(actionsConfigPanel, &ActionsTabPanel::refreshActiveWindowRequested, this, &FocusFlowMainWindow::refreshActiveWindowInfo);

    mappingsConfigWidget = new MappingsTabPanel(actionManager, dbusListener, this);

    tabWidget->addTab(actionsConfigPanel, "Actions");
    tabWidget->addTab(mappingsConfigWidget, "Mappings");
    mainLayout->addWidget(tabWidget);

    centralWidget->setLayout(mainLayout);
    setCentralWidget(centralWidget);
}

void FocusFlowMainWindow::setupTrayIcon() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    trayIcon = new QSystemTrayIcon(QIcon(":/icons/focusflow.svg"), this);
    trayMenu = new QMenu(this);
    showAction = trayMenu->addAction("Show FocusFlow", this, &FocusFlowMainWindow::showFromTray);
    hideAction = trayMenu->addAction("Hide FocusFlow", this, &FocusFlowMainWindow::hideToTray);
    trayMenu->addSeparator();
    quitAction = trayMenu->addAction("Quit", this, &FocusFlowMainWindow::quitApplication);

    trayIcon->setContextMenu(trayMenu);
    trayIcon->setToolTip("FocusFlow");
    connect(trayIcon, &QSystemTrayIcon::activated, this, &FocusFlowMainWindow::onTrayIconActivated);
    trayIcon->show();
}

void FocusFlowMainWindow::loadActionList() {
    actionsConfigPanel->setActions(actionManager->getActions());
}

std::string FocusFlowMainWindow::defaultConfigPath() const {
    return (QDir::homePath() + "/.config/focusflow/actions.json").toStdString();
}

void FocusFlowMainWindow::updateActiveWindowDisplay(const WindowInfo& windowInfo) {
    actionsConfigPanel->setActiveWindowInfo(windowInfo);
}

void FocusFlowMainWindow::refreshActiveWindowInfo() {
    if (dbusListener == nullptr) {
        return;
    }

    const WindowInfo window = dbusListener->GetActiveWindow();
    updateActiveWindowDisplay(window);
}

void FocusFlowMainWindow::onDaemonActiveWindowChanged(const QString& windowClass,
                                      const QString& windowTitle,
                                      const QString& windowId) {
        updateActiveWindowDisplay(WindowInfo{
            .windowClass = windowClass,
            .windowTitle = windowTitle,
            .windowId = windowId
        });
    }

void FocusFlowMainWindow::onAddAction() {
    QDialog dialog(this);
    dialog.setWindowTitle("Add New Action");
    dialog.setGeometry(200, 200, 400, 250);

    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    QLabel* nameLabel = new QLabel("Action Name:", &dialog);
    QLineEdit* nameEdit = new QLineEdit(&dialog);

    layout->addWidget(nameLabel);
    layout->addWidget(nameEdit);
    layout->addWidget(new QLabel("Start and end commands can be added after creation.", &dialog));

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    QPushButton* okButton = new QPushButton("OK", &dialog);
    QPushButton* cancelButton = new QPushButton("Cancel", &dialog);
    connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);
    buttonLayout->addWidget(okButton);
    buttonLayout->addWidget(cancelButton);
    layout->addLayout(buttonLayout);

    if (dialog.exec() == QDialog::Accepted && !nameEdit->text().trimmed().isEmpty()) {
        Action newAction;
        newAction.name = nameEdit->text().trimmed().toStdString();
        actionManager->addAction(newAction);
        loadActionList();
    }
}

void FocusFlowMainWindow::onEditAction() {
    const int currentRow = actionsConfigPanel->selectedActionIndex();
    if (currentRow < 0) {
        QMessageBox::warning(this, "No Selection", "Please select an action to edit.");
        return;
    }

    const Action originalAction = actionManager->getActions().at(static_cast<size_t>(currentRow));
    Action updatedAction = originalAction;

    QDialog dialog(this);
    dialog.setWindowTitle("Edit Action: " + QString::fromStdString(originalAction.name));
    dialog.setGeometry(200, 150, 500, 400);

    QVBoxLayout* layout = new QVBoxLayout(&dialog);

    QLabel* nameLabel = new QLabel("Action Name:", &dialog);
    QLineEdit* nameEdit = new QLineEdit(QString::fromStdString(originalAction.name), &dialog);
    layout->addWidget(nameLabel);
    layout->addWidget(nameEdit);

    QLabel* startLabel = new QLabel("Start Actions:", &dialog);
    QListWidget* startList = new QListWidget(&dialog);
    for (const auto& cmd : originalAction.startActions) {
        startList->addItem(QString::fromStdString(cmd));
    }
    layout->addWidget(startLabel);
    layout->addWidget(startList);

    QHBoxLayout* startButtonLayout = new QHBoxLayout();
    QPushButton* addStartButton = new QPushButton("Add Start Action", &dialog);
    QPushButton* removeStartButton = new QPushButton("Remove", &dialog);
    startButtonLayout->addWidget(addStartButton);
    startButtonLayout->addWidget(removeStartButton);
    layout->addLayout(startButtonLayout);

    QLabel* endLabel = new QLabel("End Actions:", &dialog);
    QListWidget* endList = new QListWidget(&dialog);
    for (const auto& cmd : originalAction.endActions) {
        endList->addItem(QString::fromStdString(cmd));
    }
    layout->addWidget(endLabel);
    layout->addWidget(endList);

    QHBoxLayout* endButtonLayout = new QHBoxLayout();
    QPushButton* addEndButton = new QPushButton("Add End Action", &dialog);
    QPushButton* removeEndButton = new QPushButton("Remove", &dialog);
    endButtonLayout->addWidget(addEndButton);
    endButtonLayout->addWidget(removeEndButton);
    layout->addLayout(endButtonLayout);

    auto syncList = [](QListWidget* listWidget) {
        std::vector<std::string> commands;
        commands.reserve(static_cast<size_t>(listWidget->count()));
        for (int index = 0; index < listWidget->count(); ++index) {
            commands.push_back(listWidget->item(index)->text().toStdString());
        }
        return commands;
    };

    connect(addStartButton, &QPushButton::clicked, &dialog, [startList]() {
        bool accepted = false;
        const QString text = QInputDialog::getText(startList, "Add Start Action", "Command:", QLineEdit::Normal, "", &accepted);
        if (accepted && !text.trimmed().isEmpty()) {
            startList->addItem(text.trimmed());
        }
    });
    connect(removeStartButton, &QPushButton::clicked, &dialog, [startList]() {
        delete startList->takeItem(startList->currentRow());
    });
    connect(addEndButton, &QPushButton::clicked, &dialog, [endList]() {
        bool accepted = false;
        const QString text = QInputDialog::getText(endList, "Add End Action", "Command:", QLineEdit::Normal, "", &accepted);
        if (accepted && !text.trimmed().isEmpty()) {
            endList->addItem(text.trimmed());
        }
    });
    connect(removeEndButton, &QPushButton::clicked, &dialog, [endList]() {
        delete endList->takeItem(endList->currentRow());
    });

    QHBoxLayout* okCancelLayout = new QHBoxLayout();
    QPushButton* okButton = new QPushButton("OK", &dialog);
    QPushButton* cancelButton = new QPushButton("Cancel", &dialog);
    connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);
    okCancelLayout->addWidget(okButton);
    okCancelLayout->addWidget(cancelButton);
    layout->addLayout(okCancelLayout);

    if (dialog.exec() == QDialog::Accepted) {
        updatedAction.name = nameEdit->text().trimmed().toStdString();
        updatedAction.startActions = syncList(startList);
        updatedAction.endActions = syncList(endList);
        actionManager->updateAction(static_cast<size_t>(currentRow), updatedAction);
        loadActionList();
    }
}

void FocusFlowMainWindow::onDeleteAction() {
    const int currentRow = actionsConfigPanel->selectedActionIndex();
    if (currentRow < 0) {
        QMessageBox::warning(this, "No Selection", "Please select an action to delete.");
        return;
    }

    const QMessageBox::StandardButton reply = QMessageBox::question(this, "Confirm Delete",
        "Are you sure you want to delete this action?");

    if (reply == QMessageBox::Yes) {
        actionManager->removeAction(static_cast<size_t>(currentRow));
        loadActionList();
    }
}

void FocusFlowMainWindow::onSave() {
    const std::string configPath = actionManager->getConfigPath().empty() ? defaultConfigPath() : actionManager->getConfigPath();
    if (actionManager->saveActions(configPath)) {
        QMessageBox::information(this, "Success",
            "Actions saved successfully.\n" + QString::fromStdString(configPath));
        return;
    }

    QMessageBox::critical(this, "Error", "Failed to save actions.");
}

void FocusFlowMainWindow::onLoad() {
    const std::string configPath = actionManager->getConfigPath().empty() ? defaultConfigPath() : actionManager->getConfigPath();
    if (actionManager->loadActions(configPath)) {
        loadActionList();
        QMessageBox::information(this, "Success",
            "Actions loaded successfully from:\n" + QString::fromStdString(configPath));
        return;
    }

    QMessageBox::critical(this, "Error",
        "Failed to load actions from:\n" + QString::fromStdString(configPath));
}

void FocusFlowMainWindow::onTrayIconActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
        if (isVisible() && !isMinimized()) {
            hideToTray();
        } else {
            showFromTray();
        }
    }
}

void FocusFlowMainWindow::showFromTray() {
    showNormal();
    raise();
    activateWindow();
}

void FocusFlowMainWindow::hideToTray() {
    hide();
}

void FocusFlowMainWindow::quitApplication() {
    quitting = true;
    if (trayIcon != nullptr) {
        trayIcon->hide();
    }
    QApplication::quit();
}

void FocusFlowMainWindow::closeEvent(QCloseEvent* event) {
    if (!quitting && trayIcon != nullptr && trayIcon->isVisible()) {
        hideToTray();
        event->ignore();
        return;
    }

    QMainWindow::closeEvent(event);
}

void FocusFlowMainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::WindowStateChange && isMinimized() && trayIcon != nullptr && trayIcon->isVisible()) {
        QTimer::singleShot(0, this, &FocusFlowMainWindow::hideToTray);
    }

    QMainWindow::changeEvent(event);
}
