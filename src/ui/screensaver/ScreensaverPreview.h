// Kaeru — bounded live preview widget. Uses the exact same renderer
// implementation as fullscreen mode. Its timer runs only while the
// widget is visible (i.e. while the Screen Saver page is selected).
#pragma once
#include <QElapsedTimer>
#include <QWidget>
#include <memory>

class QTimer;

namespace kaeru {

class ScreensaverRenderer;

class ScreensaverPreview final : public QWidget {
    Q_OBJECT
public:
    explicit ScreensaverPreview(QWidget* parent = nullptr);
    ~ScreensaverPreview() override;

    void setScreensaver(const QString& rendererId, const QVariantMap& config,
                        const QString& assetDir = QString());
    void setPreviewEnabled(bool enabled);

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void updateTimerState();

    std::unique_ptr<ScreensaverRenderer> m_renderer;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_epoch;
    bool m_pageVisible = false;
    bool m_enabled = true;
};

} // namespace kaeru
