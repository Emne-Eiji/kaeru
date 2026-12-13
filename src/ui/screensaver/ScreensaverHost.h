// Kaeru — one fullscreen screensaver window for a single display.
// The host owns presentation only: dismissal input, cursor hiding, and
// scaling the renderer's low-resolution frame with smoothing disabled.
// It has no knowledge of power management or Keep Awake.
#pragma once
#include <QWidget>
#include <memory>

namespace kaeru {

class ScreensaverController;
class ScreensaverRenderer;

class ScreensaverHost final : public QWidget {
    Q_OBJECT
public:
    ScreensaverHost(ScreensaverController* controller,
                    std::unique_ptr<ScreensaverRenderer> renderer, QWidget* parent = nullptr);
    ~ScreensaverHost() override;

    void startRenderer(const QVariantMap& config, const QString& assetDir);

signals:
    void dismissed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    bool dismissAllowed() const;

    ScreensaverController* m_controller = nullptr;
    std::unique_ptr<ScreensaverRenderer> m_renderer;
    qint64 m_shownAtMs = 0;
    QPoint m_firstMousePos;
    bool m_haveMousePos = false;
};

} // namespace kaeru
