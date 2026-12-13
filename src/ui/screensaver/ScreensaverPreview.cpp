#include "ScreensaverPreview.h"

#include "screensaver/ScreensaverRegistry.h"
#include "screensaver/ScreensaverRenderer.h"

#include <QPainter>
#include <QTimer>

namespace kaeru {

ScreensaverPreview::ScreensaverPreview(QWidget* parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
{
    setMinimumSize(320, 180);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::black);
    setPalette(pal);
    m_timer->setInterval(33);  // preview cadence (~30 FPS)
    connect(m_timer, &QTimer::timeout, this, [this] { update(); });
}

ScreensaverPreview::~ScreensaverPreview()
{
    if (m_renderer)
        m_renderer->stop();
}

void ScreensaverPreview::setScreensaver(const QString& rendererId, const QVariantMap& config,
                                        const QString& assetDir)
{
    auto renderer = ScreensaverRegistry::create(rendererId);
    if (m_renderer)
        m_renderer->stop();
    m_renderer = std::move(renderer);
    if (m_renderer)
        m_renderer->start(config, 0, assetDir);
    m_epoch.start();
    updateTimerState();
    update();
}

void ScreensaverPreview::setPreviewEnabled(bool enabled)
{
    m_enabled = enabled;
    updateTimerState();
    update();
}

void ScreensaverPreview::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_pageVisible = true;
    if (!m_epoch.isValid())
        m_epoch.start();
    updateTimerState();
}

void ScreensaverPreview::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    m_pageVisible = false;
    m_timer->stop();
}

void ScreensaverPreview::updateTimerState()
{
    const bool active = m_enabled && m_pageVisible && m_renderer && m_renderer->animated();
    if (active)
        m_timer->start();
    else
        m_timer->stop();
}

void ScreensaverPreview::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);
    if (m_renderer) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        m_renderer->render(painter, rect(), m_epoch.elapsed());
    }
}

} // namespace kaeru
