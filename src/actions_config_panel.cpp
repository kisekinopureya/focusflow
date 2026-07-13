#include "actions_config_panel.h"
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <utility>
#include "dbus_listener.h"

ActionsTabPanel::ActionsTabPanel(std::shared_ptr<ActionManager> actionManager, DBusListener* dbusListener, QWidget* parent)
    : QWidget(parent),
      actionManager(std::move(actionManager)),
      dbusListener(dbusListener),
      actionListWidget(nullptr),
      activeWindowClassValueLabel(nullptr),
      activeWindowTitleValueLabel(nullptr),
      activeWindowIdValueLabel(nullptr),
      refreshActiveWindowButton(nullptr),
      addButton(nullptr),
      editButton(nullptr),
      deleteButton(nullptr),
      saveButton(nullptr),
      loadButton(nullptr) {
    setupUI();
}

void ActionsTabPanel::setupUI() {
    auto* layout = new QVBoxLayout(this);

    auto* listLabel = new QLabel("Actions:", this);
    layout->addWidget(listLabel);

    actionListWidget = new QListWidget(this);
    layout->addWidget(actionListWidget);

    auto* separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator);

    auto* activeWindowLabel = new QLabel("Active Window (Live):", this);
    QFont activeWindowFont = activeWindowLabel->font();
    activeWindowFont.setBold(true);
    activeWindowLabel->setFont(activeWindowFont);
    layout->addWidget(activeWindowLabel);

    auto* activeWindowLayout = new QGridLayout();
    activeWindowLayout->addWidget(new QLabel("Class:", this), 0, 0);
    activeWindowClassValueLabel = new QLabel("-", this);
    activeWindowLayout->addWidget(activeWindowClassValueLabel, 0, 1);

    activeWindowLayout->addWidget(new QLabel("Title:", this), 1, 0);
    activeWindowTitleValueLabel = new QLabel("-", this);
    activeWindowTitleValueLabel->setWordWrap(true);
    activeWindowLayout->addWidget(activeWindowTitleValueLabel, 1, 1);

    activeWindowLayout->addWidget(new QLabel("Window ID:", this), 2, 0);
    activeWindowIdValueLabel = new QLabel("-", this);
    activeWindowLayout->addWidget(activeWindowIdValueLabel, 2, 1);
    layout->addLayout(activeWindowLayout);

    auto* activeWindowButtonLayout = new QHBoxLayout();
    refreshActiveWindowButton = new QPushButton("Refresh Active Window", this);
    connect(refreshActiveWindowButton, &QPushButton::clicked, this, &ActionsTabPanel::refreshActiveWindowRequested);
    activeWindowButtonLayout->addWidget(refreshActiveWindowButton);
    activeWindowButtonLayout->addStretch();
    layout->addLayout(activeWindowButtonLayout);

    auto* buttonLayout = new QHBoxLayout();
    addButton = new QPushButton("Add Action", this);
    editButton = new QPushButton("Edit Action", this);
    deleteButton = new QPushButton("Delete Action", this);
    connect(addButton, &QPushButton::clicked, this, &ActionsTabPanel::addActionRequested);
    connect(editButton, &QPushButton::clicked, this, &ActionsTabPanel::editActionRequested);
    connect(deleteButton, &QPushButton::clicked, this, &ActionsTabPanel::deleteActionRequested);
    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(editButton);
    buttonLayout->addWidget(deleteButton);
    buttonLayout->addStretch();
    layout->addLayout(buttonLayout);

    auto* fileLayout = new QHBoxLayout();
    saveButton = new QPushButton("Save", this);
    loadButton = new QPushButton("Load", this);
    connect(saveButton, &QPushButton::clicked, this, &ActionsTabPanel::saveRequested);
    connect(loadButton, &QPushButton::clicked, this, &ActionsTabPanel::loadRequested);
    fileLayout->addWidget(saveButton);
    fileLayout->addWidget(loadButton);
    fileLayout->addStretch();
    layout->addLayout(fileLayout);
}

void ActionsTabPanel::setActions(const std::vector<Action>& actions) {
    actionListWidget->clear();
    for (const auto& action : actions) {
        QString text = QString::fromStdString(action.name);
        text += " [" + QString::number(action.startActions.size()) + " start, ";
        text += QString::number(action.endActions.size()) + " end]";
        actionListWidget->addItem(text);
    }
}

void ActionsTabPanel::setActiveWindowInfo(const WindowInfo& windowInfo) {
    activeWindowClassValueLabel->setText(windowInfo.windowClass.isEmpty() ? "(none)" : windowInfo.windowClass);
    activeWindowTitleValueLabel->setText(windowInfo.windowTitle.isEmpty() ? "(none)" : windowInfo.windowTitle);
    activeWindowIdValueLabel->setText(windowInfo.windowId.isEmpty() ? "(none)" : windowInfo.windowId);
}

int ActionsTabPanel::selectedActionIndex() const {
    return actionListWidget->currentRow();
}
