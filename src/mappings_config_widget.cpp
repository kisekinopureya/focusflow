#include "mappings_config_widget.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <iostream>
#include <utility>
#include "dbus_listener.h"

namespace {
QString resolveMappingConfigPath() {
    return QDir(QDir::homePath() + "/.config/focusflow").filePath("mappings.json");
}
}  // namespace

MappingsTabPanel::MappingsTabPanel(std::shared_ptr<ActionManager> actionManager, DBusListener* dbusListener, QWidget* parent)
    : QWidget(parent),
      actionManager(std::move(actionManager)),
      dbusListener(dbusListener),
      activeWindowHistoryListWidget(nullptr),
      mappingsListWidget(nullptr) {
    setupUI();
    loadMappingsFromConfig();

    if (dbusListener != nullptr) {
        connect(dbusListener, &DBusListener::ActiveWindowChanged,
                this, &MappingsTabPanel::onDaemonActiveWindowChanged);
    }

    QTimer* refreshTimer = new QTimer(this);
    connect(refreshTimer, &QTimer::timeout, this, &MappingsTabPanel::refreshActiveWindowInfo);
    refreshTimer->start(1000);
    refreshActiveWindowInfo();
}

void MappingsTabPanel::setupUI() {
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel("Window-to-action mappings from FocusFlow config:", this));

    activeWindowHistoryListWidget = new QListWidget(this);
    layout->addWidget(activeWindowHistoryListWidget);

    auto* mappingButtonLayout = new QHBoxLayout();
    auto* addMappingButton = new QPushButton("Add Mapping for Selected Window", this);
    auto* removeMappingButton = new QPushButton("Remove Selected Mapping", this);
    auto* saveMappingsButton = new QPushButton("Save Mappings", this);
    connect(addMappingButton, &QPushButton::clicked, this, &MappingsTabPanel::addMappingForSelectedWindow);
    connect(removeMappingButton, &QPushButton::clicked, this, &MappingsTabPanel::removeSelectedMapping);
    connect(saveMappingsButton, &QPushButton::clicked, this, &MappingsTabPanel::saveMappings);
    mappingButtonLayout->addWidget(addMappingButton);
    mappingButtonLayout->addWidget(removeMappingButton);
    mappingButtonLayout->addWidget(saveMappingsButton);
    mappingButtonLayout->addStretch();
    layout->addLayout(mappingButtonLayout);

    layout->addWidget(new QLabel("Current mappings:", this));
    mappingsListWidget = new QListWidget(this);
    layout->addWidget(mappingsListWidget);
    layout->addStretch();
}

std::string MappingsTabPanel::mappingConfigPath() const {
    return resolveMappingConfigPath().toStdString();
}

void MappingsTabPanel::loadMappingsFromConfig() {
    currentMappings.clear();
    if (mappingsListWidget != nullptr) {
        mappingsListWidget->clear();
    }

    const QString configPath = QString::fromStdString(mappingConfigPath());
    QFile file(configPath);
    if (!file.exists()) {
        std::cerr << "Mappings file does not exist yet: " << qPrintable(configPath) << '\n';
        return;
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        std::cerr << "Failed to open mappings file: " << qPrintable(configPath) << '\n';
        return;
    }

    const QByteArray contents = file.readAll();
    file.close();

    try {
        const auto parsed = json::parse(contents.toStdString());
        if (parsed.is_object()) {
            const json* mappingObject = nullptr;
            if (parsed.contains("mappings") && parsed.at("mappings").is_object()) {
                mappingObject = &parsed.at("mappings");
            } else {
                mappingObject = &parsed;
            }

            for (auto it = mappingObject->begin(); it != mappingObject->end(); ++it) {
                currentMappings[it.key()] = it.value().get<std::string>();
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Failed to parse mappings JSON: " << e.what() << '\n';
    }

    if (mappingsListWidget != nullptr) {
        for (const auto& [windowKey, target] : currentMappings) {
            mappingsListWidget->addItem(QString::fromStdString(windowKey) + " -> " + QString::fromStdString(target));
        }
    }
}

bool MappingsTabPanel::saveMappingsToConfig() {
    const QString configPath = QString::fromStdString(mappingConfigPath());
    const QFileInfo fileInfo(configPath);
    if (!fileInfo.exists()) {
        QDir().mkpath(fileInfo.absolutePath());
    }

    json mappingJson = json::object();
    json mappingObject = json::object();
    for (const auto& [windowKey, target] : currentMappings) {
        mappingObject[windowKey] = target;
    }
    mappingJson["mappings"] = mappingObject;

    QSaveFile saveFile(configPath);
    if (!saveFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        std::cerr << "Failed to open mappings file for writing: " << qPrintable(configPath) << '\n';
        return false;
    }

    QTextStream out(&saveFile);
    out << QString::fromStdString(mappingJson.dump(2));
    out << "\n";

    if (!saveFile.commit()) {
        std::cerr << "Failed to commit mappings file: " << qPrintable(configPath) << '\n';
        return false;
    }

    return true;
}

bool MappingsTabPanel::hasWindowData(const WindowInfo& window) const {
    return !window.windowClass.isEmpty()
        || !window.windowTitle.isEmpty()
        || !window.windowId.isEmpty();
}

MappingsTabPanel::HistorySelection MappingsTabPanel::captureHistorySelection() const {
    HistorySelection selection;
    if (activeWindowHistoryListWidget != nullptr) {
        selection.row = activeWindowHistoryListWidget->currentRow();
        if (selection.row >= 0) {
            selection.text = activeWindowHistoryListWidget->currentItem()->text();
        }
    }
    return selection;
}

void MappingsTabPanel::addOrUpdateHistory(const WindowInfo& window) {
    bool updatedExistingEntry = false;
    for (auto& entry : activeWindowHistory) {
        if (!window.windowId.isEmpty() && entry.id == window.windowId) {
            entry.className = window.windowClass;
            entry.title = window.windowTitle;
            entry.id = window.windowId;
            updatedExistingEntry = true;
            break;
        }
    }

    if (!updatedExistingEntry) {
        WindowSnapshot snapshot;
        snapshot.className = window.windowClass;
        snapshot.title = window.windowTitle;
        snapshot.id = window.windowId;
        activeWindowHistory.push_back(snapshot);
    }
}

void MappingsTabPanel::rebuildHistoryList() {
    if (activeWindowHistoryListWidget != nullptr) {
        activeWindowHistoryListWidget->clear();
        for (const auto& item : activeWindowHistory) {
            activeWindowHistoryListWidget->addItem(item.displayText());
        }
    }
}

void MappingsTabPanel::restoreHistorySelection(const HistorySelection& selection) {
    if (activeWindowHistoryListWidget != nullptr && selection.row >= 0) {
        if (selection.row < activeWindowHistoryListWidget->count()) {
            activeWindowHistoryListWidget->setCurrentRow(selection.row);
        } else if (!selection.text.isEmpty()) {
            for (int index = 0; index < activeWindowHistoryListWidget->count(); ++index) {
                if (activeWindowHistoryListWidget->item(index)->text() == selection.text) {
                    activeWindowHistoryListWidget->setCurrentRow(index);
                    break;
                }
            }
        }
    }
}

void MappingsTabPanel::updateActiveWindowHistory(const WindowInfo& window) {
    if (!hasWindowData(window)) {
        return;
    }

    auto selection = captureHistorySelection();

    addOrUpdateHistory(window);

    rebuildHistoryList();

    restoreHistorySelection(selection);
}

void MappingsTabPanel::refreshActiveWindowInfo() {
    if (dbusListener == nullptr) {
        return;
    }

    const WindowInfo window = dbusListener->GetActiveWindow();

    updateActiveWindowHistory(window);
}

void MappingsTabPanel::onDaemonActiveWindowChanged(const QString& windowClass,
                                      const QString& windowTitle,
                                      const QString& windowId) {
    updateActiveWindowHistory(WindowInfo{
            .windowClass = windowClass,
            .windowTitle = windowTitle,
            .windowId = windowId
        });
}

std::optional<MappingsTabPanel::WindowSelection> MappingsTabPanel::selectedWindow() const {
    QString classKey;
    QString titleKey;
    if (activeWindowHistoryListWidget != nullptr && activeWindowHistoryListWidget->currentRow() >= 0) {
        const auto& snapshot = activeWindowHistory.at(static_cast<size_t>(activeWindowHistoryListWidget->currentRow()));
        classKey = snapshot.className.isEmpty() ? QString() : snapshot.className;
        titleKey = snapshot.title.isEmpty() ? QString() : snapshot.title;
    }

    WindowSelection selection{classKey, titleKey};
    if (!selection.isValid()) {
        return std::nullopt;
    }

    return selection;
}

MappingsTabPanel::MappingDialogResult MappingsTabPanel::showAddMappingDialog(const WindowSelection& selection) {
    QDialog dialog(this);
    dialog.setWindowTitle("Add Mapping");
    dialog.setGeometry(200, 200, 400, 180);

    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    QCheckBox* useTitleCheckBox = new QCheckBox("Use window title", &dialog);
    layout->addWidget(useTitleCheckBox);

    QLabel* promptLabel = new QLabel(formatPrompt(selection.fallbackKey(), useTitleCheckBox->isChecked()), &dialog);
    layout->addWidget(promptLabel);

    QComboBox* targetComboBox = new QComboBox(&dialog);
    targetComboBox->setEditable(false);
    populateActionCombo(targetComboBox);
    layout->addWidget(targetComboBox);

    connect(useTitleCheckBox, &QCheckBox::toggled, &dialog, [this, promptLabel, selection](bool checked) {
        promptLabel->setText(formatPrompt(selection.fallbackKey(), checked));
    });

    QHBoxLayout* buttonsLayout = new QHBoxLayout();
    QPushButton* okButton = new QPushButton("OK", &dialog);
    QPushButton* cancelButton = new QPushButton("Cancel", &dialog);
    if (targetComboBox->count() == 0 || targetComboBox->currentText() == "No actions available") {
        okButton->setEnabled(false);
    }
    connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);
    buttonsLayout->addWidget(okButton);
    buttonsLayout->addWidget(cancelButton);
    layout->addLayout(buttonsLayout);

    if (dialog.exec() != QDialog::Accepted) {
        return {QString(), QString(), false};
    }

    const QString target = targetComboBox->currentText().trimmed();
    if (target.isEmpty() || target == "No actions available") {
        return {QString(), QString(), false};
    }

    QString selectedKey = selection.key(useTitleCheckBox->isChecked());
    if (useTitleCheckBox->isChecked()) {
        selectedKey.prepend('=');
    }

    return {selectedKey, target, true};
}

QString MappingsTabPanel::formatPrompt(const QString& key, bool useTitle) const {
    return QString("Target action for '%1':").arg(useTitle ? "=" + key : key);
}

void MappingsTabPanel::populateActionCombo(QComboBox* combo) {
    for (const auto& action : actionManager->getActions()) {
        combo->addItem(QString::fromStdString(action.name));
    }

    if (combo->count() == 0) {
        combo->addItem("No actions available");
    }
}

void MappingsTabPanel::saveMapping(const QString& key, const QString& target) {
    currentMappings[key.toStdString()] = target.toStdString();

    if (saveMappingsToConfig()) {
        loadMappingsFromConfig();
    } else {
        QMessageBox::warning(this, "Save Failed", "The mappings could not be saved to the config file.");
    }
}

void MappingsTabPanel::addMappingForSelectedWindow() {
    auto selection = selectedWindow();
    if (!selection) {
        QMessageBox::warning(this, "No Window Selected", "Select a known window or refresh the active window first.");
        return;
    }

    auto result = showAddMappingDialog(*selection);
    if (!result.accepted) {
        return;
    }

    saveMapping(result.key, result.target);
}

void MappingsTabPanel::removeSelectedMapping() {
    if (mappingsListWidget == nullptr || mappingsListWidget->currentRow() < 0) {
        QMessageBox::warning(this, "No Selection", "Please select a mapping to remove.");
        return;
    }

    const QString selectedText = mappingsListWidget->currentItem()->text();
    const qsizetype separatorIndex = selectedText.indexOf(" -> ");
    if (separatorIndex < 0) {
        return;
    }

    const std::string windowKey = selectedText.left(separatorIndex).toStdString();
    currentMappings.erase(windowKey);
    if (saveMappingsToConfig()) {
        loadMappingsFromConfig();
    } else {
        QMessageBox::warning(this, "Save Failed", "The mappings could not be saved to the config file.");
    }
}

void MappingsTabPanel::saveMappings() {
    if (saveMappingsToConfig()) {
        loadMappingsFromConfig();
        QMessageBox::information(this, "Mappings Saved", "Mappings were saved to " + QString::fromStdString(mappingConfigPath()));
    } else {
        QMessageBox::warning(this, "Save Failed", "The mappings could not be saved to the config file.");
    }
}
