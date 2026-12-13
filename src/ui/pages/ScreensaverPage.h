// Kaeru — Screen Saver management page: installed list, live preview,
// Run, generic schema-driven customization, and package import/remove.
#pragma once
#include "screensaver/PackageImporter.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QResizeEvent;
class QScrollArea;

namespace kaeru {

class Application;
class ScreensaverController;
class ScreensaverPreview;

class ScreensaverPage final : public QWidget {
    Q_OBJECT
public:
    ScreensaverPage(Application* app, ScreensaverController* controller, QWidget* parent = nullptr);

    void refresh();

private:
    struct Entry {
        QString entryId;     // settings namespace (built-in id or package id)
        QString rendererId;  // allow-listed renderer
        QString name;
        QString description;
        bool imported = false;
        ScreensaverPackage package;  // valid when imported
        QString assetDir;
    };

    QWidget* sectionCard(const QString& title);
    void rebuildEntries();
    void rebuildDetails();
    void updateColorNoteMinimumHeight();
    void updateDetailsLayout();
    static int colorColumnsForWidth(int pageWidth);
    void resizeEvent(QResizeEvent* event) override;
    void rebuildCustomization(const Entry& entry);
    QVariantMap effectiveConfig(const Entry& entry) const;
    void persistFromControls(const Entry& entry);
    void updateActionStates();
    QPixmap thumbnailFor(const Entry& entry);
    const Entry* currentEntry() const;

    Application* m_app = nullptr;
    ScreensaverController* m_controller = nullptr;

    QListWidget* m_list = nullptr;
    QLabel* m_nameLabel = nullptr;
    QLabel* m_descLabel = nullptr;
    QLabel* m_metaLabel = nullptr;
    ScreensaverPreview* m_preview = nullptr;
    QPushButton* m_runButton = nullptr;
    QPushButton* m_importButton = nullptr;
    QPushButton* m_removeButton = nullptr;
    QWidget* m_customCard = nullptr;
    QWidget* m_customBox = nullptr;
    QLabel* m_customWarning = nullptr;
    QLabel* m_colorNote = nullptr;
    QScrollArea* m_detailsScroll = nullptr;
    QWidget* m_detailsContent = nullptr;
    int m_colorColumns = 6;

    QList<Entry> m_entries;
    QMap<QString, QWidget*> m_controls;                 // setting key -> control
    QMap<QString, QList<QCheckBox*>> m_colorControls;   // setting key -> boxes
};

} // namespace kaeru
