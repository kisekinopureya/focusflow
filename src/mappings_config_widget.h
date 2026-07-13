#pragma once

#include <QComboBox>
#include <QListWidget>
#include <QWidget>
#include <map>
#include <memory>
#include <vector>
#include "action_manager.h"
#include "dbus_listener.h"

class DBusListener;

class MappingsTabPanel : public QWidget {
    Q_OBJECT

public:
    explicit MappingsTabPanel(std::shared_ptr<ActionManager> actionManager, DBusListener* dbusListener, QWidget* parent = nullptr);

private:
    struct WindowSelection {
        QString classKey;
        QString titleKey;

        QString fallbackKey() const {
            return classKey.isEmpty() ? titleKey : classKey;
        }

        bool isValid() const {
            const auto key = fallbackKey();
            return !key.isEmpty() && key != "-" && !key.startsWith('(');
        }

        QString key(bool useTitle) const
        {
            if (useTitle) {
                return titleKey.isEmpty() ? fallbackKey() : titleKey;
            }

            return classKey.isEmpty() ? fallbackKey() : classKey;
        }
    };

    struct MappingDialogResult {
        QString key;
        QString target;
        bool accepted;
    };

    void addMappingForSelectedWindow();
    void removeSelectedMapping();
    void saveMappings();
    void refreshActiveWindowInfo();
    void onDaemonActiveWindowChanged(const QString& windowClass,
                                      const QString& windowTitle,
                                      const QString& windowId);

    void setupUI();
    void loadMappingsFromConfig();
    bool saveMappingsToConfig();
    void updateActiveWindowHistory(const WindowInfo& window);
    std::string mappingConfigPath() const;

    std::optional<WindowSelection> selectedWindow() const;
    MappingDialogResult showAddMappingDialog(const WindowSelection& selection);
    QString formatPrompt(const QString& key, bool useTitle) const;
    void populateActionCombo(QComboBox* combo);
    void saveMapping(const QString& key, const QString& target);

    struct WindowSnapshot {
        QString className;
        QString title;
        QString id;

        QString displayText() const {
            return (className.isEmpty() ? title : className)
                   + " | "
                   + title;
        }
    };

    struct HistorySelection {
        int row = -1;
        QString text;
    };

    std::shared_ptr<ActionManager> actionManager;
    DBusListener* dbusListener;
    QListWidget* activeWindowHistoryListWidget;
    QListWidget* mappingsListWidget;
    std::map<std::string, std::string> currentMappings;
    std::vector<WindowSnapshot> activeWindowHistory;

    bool hasWindowData(const WindowInfo& window) const;
    HistorySelection captureHistorySelection() const;
    void addOrUpdateHistory(const WindowInfo& window);
    void rebuildHistoryList();
    void restoreHistorySelection(const HistorySelection& selection);
};
