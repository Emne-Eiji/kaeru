#include "ScreensaverHost.h"
#include "ScreensaverController.h"
#include "screensaver/ScreensaverRenderer.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

namespace kaeru {

ScreensaverHost::ScreensaverHost(ScreensaverController* controller,
                                 std::unique_ptr<ScreensaverRenderer> renderer, QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    , m_controller(controller)
    , m_renderer(std::move(renderer))
{
    setAttribute(Qt::WA_DeleteOnClose, false);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setCursor(Qt::BlankCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::black);
    setPalette(pal);
}

ScreensaverHost::~ScreensaverHost()
{
    if (m_renderer)
        m_renderer->stop();
}

void ScreensaverHost::startRenderer(const QVariantMap& config, const QString& assetDir)
{
    if (m_renderer)
        m_renderer->start(config, 0, assetDir);
    m_shownAtMs = m_controller ? m_controller->elapsedMs() : 0;
    m_haveMousePos = false;
}

void ScreensaverHost::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_shownAtMs = m_controller ? m_controller->elapsedMs() : 0;
    setFocus();
}

bool ScreensaverHost::dismissAllowed() const
{
    // Grace period so the click that launched the saver can never
    // immediately dismiss it.
    return !m_controller || (m_controller->elapsedMs() - m_shownAtMs) > 300;
}

void ScreensaverHost::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    if (m_renderer && m_controller) {
        // Renderer paints the whole target opaque; no separate clear pass.
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        m_renderer->render(painter, rect(), m_controller->elapsedMs());
    } else {
        painter.fillRect(rect(), Qt::black);
    }
}

void ScreensaverHost::keyPressEvent(QKeyEvent* event)
{
    if (dismissAllowed())
        emit dismissed();
    event->accept();
}

void ScreensaverHost::mousePressEvent(QMouseEvent* event)
{
    if (dismissAllowed())
        emit dismissed();
    event->accept();
}

void ScreensaverHost::mouseMoveEvent(QMouseEvent* event)
{
    if (dismissAllowed()) {
        if (!m_haveMousePos) {
            m_firstMousePos = event->globalPosition().toPoint();
            m_haveMousePos = true;
        } else if ((event->globalPosition().toPoint() - m_firstMousePos).manhattanLength() > 10) {
            emit dismissed();
        }
    }
    event->accept();
}

void ScreensaverHost::wheelEvent(QWheelEvent* event)
{
    if (dismissAllowed())
        emit dismissed();
    event->accept();
}

} // namespace kaeru
