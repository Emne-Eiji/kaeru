#include "ScreensaverPage.h"

#include "app/Application.h"
#include "app/Paths.h"
#include "app/Settings.h"
#include "screensaver/ScreensaverRegistry.h"
#include "screensaver/ScreensaverRenderer.h"
#include "ui/screensaver/ScreensaverController.h"
#include "ui/screensaver/ScreensaverPreview.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

namespace kaeru {

namespace {

QString packagesDir()
{
    return Paths::dataDir() + QStringLiteral("/screensavers");
}

} // namespace

ScreensaverPage::ScreensaverPage(Application* app, ScreensaverController* controller,
                                 QWidget* parent)
    : QWidget(parent)
    , m_app(app)
    , m_controller(controller)
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 20, 24, 20);
    outer->setSpacing(12);

    auto* heading = new QLabel(tr("Screen Saver"), this);
    QFont headingFont = heading->font();
    headingFont.setPointSize(headingFont.pointSize() + 7);
    headingFont.setWeight(QFont::DemiBold);
    heading->setFont(headingFont);
    outer->addWidget(heading);

    auto* intro = new QLabel(
        tr("Watch a screensaver now, or import a data-only screensaver package "
           "(a ZIP with a manifest and preview image). Packages never run code: "
           "rendering always uses a built-in Kaeru renderer."),
        this);
    intro->setObjectName(QStringLiteral("Subtle"));
    intro->setWordWrap(true);
    outer->addWidget(intro);

    auto* body = new QHBoxLayout();
    body->setSpacing(12);

    // Left: installed list.
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("ScreensaverList"));
    m_list->setAccessibleName(tr("Installed screensavers"));
    m_list->setFixedWidth(260);
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        Q_UNUSED(row)
        if (const Entry* entry = currentEntry()) {
            m_app->settings()->setSelectedScreensaver(entry->entryId);
            rebuildDetails();
        }
    });
    body->addWidget(m_list);

    // Right: details + preview + actions + customization. At smaller
    // window heights the column's natural height exceeds the viewport, so
    // it scrolls vertically (Settings/About pattern) instead of squeezing
    // controls into overlap. Horizontal scrolling stays off: the content
    // width always equals the viewport width and the colour grid adapts
    // its column count to the available width.
    auto* rightScroll = new QScrollArea(this);
    rightScroll->setWidgetResizable(true);
    rightScroll->setFrameShape(QFrame::NoFrame);
    rightScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // Always reserve the vertical scrollbar width so the layout never
    // extends underneath it when scrolling becomes necessary.
    rightScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    rightScroll->setAccessibleName(tr("Screensaver details"));
    auto* right = new QWidget(rightScroll);
    rightScroll->setWidget(right);
    m_detailsScroll = rightScroll;
    m_detailsContent = right;
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(12);

    auto* detailsCard = sectionCard(tr("Preview"));
    auto* detailsLayout = qobject_cast<QVBoxLayout*>(detailsCard->layout());
    m_nameLabel = new QLabel(detailsCard);
    m_nameLabel->setObjectName(QStringLiteral("CardTitle"));
    detailsLayout->addWidget(m_nameLabel);
    m_metaLabel = new QLabel(detailsCard);
    m_metaLabel->setObjectName(QStringLiteral("Subtle"));
    m_metaLabel->setWordWrap(true);
    detailsLayout->addWidget(m_metaLabel);
    m_descLabel = new QLabel(detailsCard);
    m_descLabel->setObjectName(QStringLiteral("Subtle"));
    m_descLabel->setWordWrap(true);
    detailsLayout->addWidget(m_descLabel);

    m_preview = new ScreensaverPreview(detailsCard);
    m_preview->setFixedHeight(200);
    detailsLayout->addWidget(m_preview);

    auto* actionRow = new QHBoxLayout();
    m_runButton = new QPushButton(tr("Run"), detailsCard);
    m_runButton->setObjectName(QStringLiteral("PrimaryButton"));
    connect(m_runButton, &QPushButton::clicked, this, [this] {
        const Entry* entry = currentEntry();
        if (!entry || !m_controller)
            return;
        if (!m_controller->start(entry->rendererId, effectiveConfig(*entry), entry->assetDir))
            QMessageBox::warning(this, tr("Screen Saver"),
                                 tr("This screensaver could not be started."));
    });
    m_importButton = new QPushButton(tr("Import…"), detailsCard);
    connect(m_importButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Import screensaver package"), QString(),
            tr("Screensaver package (*.zip)"));
        if (path.isEmpty())
            return;
        QString error;
        const ScreensaverPackage pkg =
            PackageImporter::validateAndInstall(path, packagesDir(), &error);
        if (pkg.id.isEmpty()) {
            QMessageBox::warning(this, tr("Import failed"),
                                 error.isEmpty() ? tr("The package was rejected.") : error);
            return;
        }
        m_app->settings()->setSelectedScreensaver(pkg.id);
        refresh();
        QMessageBox::information(
            this, tr("Package imported"),
            tr("%1 (version %2) by %3 was imported.\nLicense: %4\n\n"
               "Integrity checksums verified. This package is unverified: "
               "Kaeru does not trust it beyond the built-in renderer it "
               "configures.")
                .arg(pkg.name, pkg.version, pkg.author, pkg.license));
    });
    m_removeButton = new QPushButton(tr("Remove"), detailsCard);
    m_removeButton->setObjectName(QStringLiteral("DangerButton"));
    connect(m_removeButton, &QPushButton::clicked, this, [this] {
        const Entry* entry = currentEntry();
        if (!entry || !entry->imported)
            return;
        const int answer = QMessageBox::warning(
            this, tr("Remove screensaver"),
            tr("Remove the imported screensaver '%1'? Its files and settings "
               "will be deleted permanently.").arg(entry->name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        QString error;
        if (!PackageImporter::removePackage(entry->package.id, packagesDir(), &error)) {
            QMessageBox::warning(this, tr("Remove failed"), error);
            return;
        }
        m_app->settings()->clearScreensaverConfig(entry->package.id);
        m_app->settings()->setSelectedScreensaver(QStringLiteral("neon-horizon"));
        refresh();
    });
    actionRow->addWidget(m_runButton);
    actionRow->addWidget(m_importButton);
    actionRow->addWidget(m_removeButton);
    actionRow->addStretch(1);
    detailsLayout->addLayout(actionRow);
    rightLayout->addWidget(detailsCard);

    m_customCard = sectionCard(tr("Customize"));
    auto* customLayout = qobject_cast<QVBoxLayout*>(m_customCard->layout());
    m_customBox = new QWidget(m_customCard);
    auto* customBoxLayout = new QVBoxLayout(m_customBox);
    customBoxLayout->setContentsMargins(0, 0, 0, 0);
    customBoxLayout->setSpacing(8);
    customLayout->addWidget(m_customBox);
    m_customWarning = new QLabel(m_customCard);
    m_customWarning->setObjectName(QStringLiteral("WarningLabel"));
    m_customWarning->setWordWrap(true);
    m_customWarning->setVisible(false);
    customLayout->addWidget(m_customWarning);
    rightLayout->addWidget(m_customCard);

    rightLayout->addStretch(1);
    body->addWidget(rightScroll, 1);
    outer->addLayout(body, 1);

    if (m_controller) {
        connect(m_controller, &ScreensaverController::runningChanged, this,
                [this] { updateActionStates(); });
    }
    refresh();
}

QWidget* ScreensaverPage::sectionCard(const QString& title)
{
    auto* frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(8);
    auto* header = new QLabel(title, frame);
    header->setObjectName(QStringLiteral("CardTitle"));
    layout->addWidget(header);
    return frame;
}

const ScreensaverPage::Entry* ScreensaverPage::currentEntry() const
{
    const int row = m_list ? m_list->currentRow() : -1;
    if (row < 0 || row >= m_entries.size())
        return nullptr;
    return &m_entries.at(row);
}

void ScreensaverPage::rebuildEntries()
{
    m_entries.clear();
    for (const ScreensaverInfo& info : ScreensaverRegistry::builtinInfos()) {
        Entry e;
        e.entryId = info.id;
        e.rendererId = info.id;
        e.name = info.displayName;
        e.description = info.description;
        e.imported = false;
        m_entries.append(e);
    }
    for (const ScreensaverPackage& pkg : PackageImporter::installedPackages(packagesDir())) {
        Entry e;
        e.entryId = pkg.id;
        e.rendererId = pkg.renderer;
        e.name = pkg.name;
        e.description = pkg.description;
        e.imported = true;
        e.package = pkg;
        e.assetDir = pkg.installDir + QStringLiteral("/resources");
        m_entries.append(e);
    }
}

QPixmap ScreensaverPage::thumbnailFor(const Entry& entry)
{
    if (entry.imported) {
        QImageReader reader(entry.package.installDir + QStringLiteral("/preview.png"));
        const QImage preview = reader.read();
        if (!preview.isNull())
            return QPixmap::fromImage(preview).scaled(112, 63, Qt::KeepAspectRatio,
                                                      Qt::SmoothTransformation);
    }
    auto renderer = ScreensaverRegistry::create(entry.rendererId);
    if (!renderer)
        return QPixmap(112, 63);
    renderer->start(effectiveConfig(entry), 0, entry.assetDir);
    QImage img(160, 90, QImage::Format_RGB32);
    img.fill(Qt::black);
    QPainter p(&img);
    renderer->render(p, img.rect(), 4000);
    p.end();
    renderer->stop();
    return QPixmap::fromImage(img).scaled(112, 63, Qt::IgnoreAspectRatio,
                                          Qt::SmoothTransformation);
}

QVariantMap ScreensaverPage::effectiveConfig(const Entry& entry) const
{
    auto renderer = ScreensaverRegistry::create(entry.rendererId);
    if (!renderer)
        return {};
    QVariantMap base = entry.imported ? entry.package.config : QVariantMap{};
    base = renderer->validateConfig(base);
    Settings* settings = m_app->settings();
    for (const SettingSpec& spec : renderer->settingsSchema()) {
        base.insert(spec.key,
                    settings->screensaverValue(entry.entryId, spec.key, base.value(spec.key)));
    }
    return renderer->validateConfig(base);
}

void ScreensaverPage::refresh()
{
    rebuildEntries();
    const QString wanted = m_app->settings()->selectedScreensaver();
    int selected = 0;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).entryId == wanted) {
            selected = i;
            break;
        }
    }
    {
        QSignalBlocker blocker(m_list);
        m_list->clear();
        for (const Entry& entry : m_entries) {
            auto* item = new QListWidgetItem(m_list);
            item->setText(entry.name);
            item->setIcon(QIcon(thumbnailFor(entry)));
            item->setSizeHint(QSize(0, 72));
        }
        if (!m_entries.isEmpty())
            m_list->setCurrentRow(selected);
    }
    rebuildDetails();
    updateActionStates();
}

void ScreensaverPage::rebuildDetails()
{
    const Entry* entry = currentEntry();
    if (!entry) {
        m_nameLabel->clear();
        m_descLabel->clear();
        m_metaLabel->clear();
        m_customCard->setVisible(false);
        if (m_preview)
            m_preview->setScreensaver(QString(), {});
        updateActionStates();
        return;
    }
    m_nameLabel->setText(entry->name);
    m_descLabel->setText(entry->description);
    if (entry->imported) {
        m_metaLabel->setText(
            tr("Imported package · version %1 · %2 · License: %3 · Unverified")
                .arg(entry->package.version, entry->package.author, entry->package.license));
    } else {
        m_metaLabel->setText(tr("Built-in screensaver"));
    }
    rebuildCustomization(*entry);
    m_preview->setScreensaver(entry->rendererId, effectiveConfig(*entry), entry->assetDir);
    updateActionStates();
    updateDetailsLayout();
}

void ScreensaverPage::updateColorNoteMinimumHeight()
{
    // The wrapped note must keep its width-aware height; otherwise the
    // layout squeezes it below heightForWidth() and clips the text when
    // the column is short on space. The width is only meaningful after
    // the first layout pass, so defer once if it is still provisional.
    if (!m_colorNote)
        return;
    if (m_colorNote->width() < 200) {
        if (isVisible()) {
            QMetaObject::invokeMethod(this, [this] { updateDetailsLayout(); },
                                      Qt::QueuedConnection);
        }
        return;
    }
    if (auto* parentLayout = m_colorNote->parentWidget()
                                 ? m_colorNote->parentWidget()->layout()
                                 : nullptr)
        parentLayout->activate();
    // Use the narrower of current and estimated width: after a shrink the
    // current width is stale (too wide), which would underestimate the
    // wrapped height and squeeze the grid below.
    int w = m_colorNote->width();
    const int estimated = width() - 400;
    if (estimated > 100)
        w = qMin(w, estimated);
    const int needed = m_colorNote->heightForWidth(w);
    if (needed > 0)
        m_colorNote->setMinimumHeight(needed);
}

void ScreensaverPage::updateDetailsLayout()
{
    // Fix the wrapped note's minimum first (width-aware), then raise the
    // scroll content's minimum height to the layout's natural height at
    // the current width. widgetResizable alone squeezes the content to
    // the viewport height and clips wrapped labels; with the minimum in
    // place the scroll area scrolls instead.
    updateColorNoteMinimumHeight();
    if (m_customBox && m_customBox->layout()) {
        m_customBox->layout()->activate();
        const int bh = m_customBox->layout()->totalMinimumSize().height();
        if (bh > 0)
            m_customBox->setMinimumHeight(bh);
    }
    if (!m_detailsContent || !m_detailsContent->layout())
        return;
    auto* layout = m_detailsContent->layout();
    layout->activate();
    const int height = qMax(layout->sizeHint().height(),
                            layout->totalMinimumSize().height());
    if (height > 0)
        m_detailsContent->setMinimumHeight(height);
}

int ScreensaverPage::colorColumnsForWidth(int pageWidth)
{
    // Page-width bands (fallback before measured layout): page = window
    // minus nav/list/margins. Measured refinement in resizeEvent and
    // rebuildCustomization() fits columns to the actual details width and
    // actual checkbox minimum widths, so labels never overflow regardless
    // of font metrics.
    if (pageWidth >= 1150)
        return 6;
    if (pageWidth >= 700)
        return 4;
    return 3;
}

void ScreensaverPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    int desired = colorColumnsForWidth(event->size().width());
    // Measured refinement: fit columns to the actual details width and
    // actual checkbox minimum widths (font-dependent), never overflowing.
    if (!m_colorControls.isEmpty() && m_customBox && m_customBox->width() > 0) {
        int minW = 0;
        for (const auto& pair : m_colorControls) {
            for (QCheckBox* box : pair)
                minW = qMax(minW, box->minimumSizeHint().width());
        }
        // Estimated from page width (see rebuildCustomization): measuring
        // the scroll content width would be circular.
        const int avail = event->size().width() - 360;
        if (minW > 0 && avail > 0)
            desired = qBound(2, avail / (minW + 8), 6);
    }
    if (desired != m_colorColumns) {
        m_colorColumns = desired;
        if (const Entry* entry = currentEntry())
            rebuildCustomization(*entry);
    }
    updateDetailsLayout();
}

void ScreensaverPage::rebuildCustomization(const Entry& entry)
{
    // Clear previous controls.
    m_controls.clear();
    m_colorControls.clear();
    m_colorNote = nullptr;
    auto* layout = qobject_cast<QVBoxLayout*>(m_customBox->layout());
    const QList<QWidget*> oldControls =
        m_customBox->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* w : oldControls) {
        layout->removeWidget(w);
        delete w;
    }
    // Measured column fitting: probe the widest checkbox label to size
    // columns against the available details width (font-dependent
    // minimums), so the grid can never overflow the card. Before layout
    // settles the box width is unreliable, so estimate from page width
    // (details ≈ page − nav/list/margins).
    int measuredColorMinW = 0;
    if (m_customBox) {
        QCheckBox probe(QStringLiteral("Violet"));
        probe.setIcon(QIcon(QPixmap(16, 16)));
        const int minW = probe.minimumSizeHint().width();
        measuredColorMinW = minW;
        // Estimate from page width (details ≈ page − nav/list/margins).
        // Measuring the scroll content itself would be circular: its width
        // grows with the grid it contains.
        const int avail = width() - 360;
        if (minW > 0 && avail > 0)
            m_colorColumns = qBound(2, avail / (minW + 8), 6);
    }
    if (m_customWarning) {
        m_customWarning->clear();
        m_customWarning->setVisible(false);
    }

    auto renderer = ScreensaverRegistry::create(entry.rendererId);
    if (!renderer)
        return;
    const QList<SettingSpec> schema = renderer->settingsSchema();
    m_customCard->setVisible(!schema.isEmpty());
    if (schema.isEmpty())
        return;

    const QVariantMap config = effectiveConfig(entry);
    Settings* settings = m_app->settings();
    Q_UNUSED(settings)

    for (const SettingSpec& spec : schema) {
        const QVariant value = config.value(spec.key, spec.deflt);
        QWidget* control = nullptr;
        switch (spec.type) {
        case SettingSpec::Type::Bool: {
            auto* check = new QCheckBox(spec.label, m_customBox);
            check->setChecked(value.toBool());
            control = check;
            connect(check, &QCheckBox::toggled, this, [this](bool) {
                if (const Entry* e = currentEntry())
                    persistFromControls(*e);
            });
            break;
        }
        case SettingSpec::Type::Int: {
            auto* row = new QWidget(m_customBox);
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            auto* label = new QLabel(spec.label, row);
            auto* spin = new QSpinBox(row);
            spin->setRange(int(spec.minValue), int(spec.maxValue));
            spin->setSingleStep(int(qMax(1.0, spec.step)));
            spin->setValue(value.toInt());
            rowLayout->addWidget(label);
            rowLayout->addStretch(1);
            rowLayout->addWidget(spin);
            control = row;
            m_controls.insert(spec.key + QStringLiteral("#spin"), spin);
            connect(spin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) {
                if (const Entry* e = currentEntry())
                    persistFromControls(*e);
            });
            break;
        }
        case SettingSpec::Type::Double: {
            auto* row = new QWidget(m_customBox);
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            auto* label = new QLabel(spec.label, row);
            auto* spin = new QDoubleSpinBox(row);
            spin->setDecimals(2);
            spin->setRange(spec.minValue, spec.maxValue);
            spin->setSingleStep(spec.step);
            spin->setValue(value.toDouble());
            spin->setSuffix(QStringLiteral(" s"));
            rowLayout->addWidget(label);
            rowLayout->addStretch(1);
            rowLayout->addWidget(spin);
            control = row;
            m_controls.insert(spec.key + QStringLiteral("#spin"), spin);
            connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
                    [this](double) {
                        if (const Entry* e = currentEntry())
                            persistFromControls(*e);
                    });
            break;
        }
        case SettingSpec::Type::Choice: {
            auto* row = new QWidget(m_customBox);
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            auto* label = new QLabel(spec.label, row);
            auto* combo = new QComboBox(row);
            for (const auto& opt : spec.options)
                combo->addItem(opt.second, opt.first);
            const int idx = combo->findData(value.toString());
            if (idx >= 0)
                combo->setCurrentIndex(idx);
            rowLayout->addWidget(label);
            rowLayout->addStretch(1);
            rowLayout->addWidget(combo);
            control = row;
            m_controls.insert(spec.key + QStringLiteral("#combo"), combo);
            connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this,
                    [this](int) {
                        if (const Entry* e = currentEntry())
                            persistFromControls(*e);
                    });
            break;
        }
        case SettingSpec::Type::ColorExclusionList: {
            auto* group = new QWidget(m_customBox);
            auto* groupLayout = new QVBoxLayout(group);
            groupLayout->setContentsMargins(0, 0, 0, 0);
            auto* label = new QLabel(spec.label, group);
            label->setObjectName(QStringLiteral("CardTitle"));
            groupLayout->addWidget(label);
            auto* note = new QLabel(
                tr("Checked colours are never shown. Uncheck none of them — "
                   "at least one colour must remain enabled. Leaving every "
                   "colour unchecked here means all colours may appear."),
                group);
            note->setObjectName(QStringLiteral("Subtle"));
            note->setWordWrap(true);
            m_colorNote = note;
            groupLayout->addWidget(note);
            const QStringList excluded = value.toStringList();
            // Responsive grid: twelve labelled checkboxes cannot fit one
            // row at narrow widths without truncating labels, so the
            // column count adapts to the available width (see resizeEvent).
            auto* grid = new QGridLayout();
            grid->setSpacing(8);
            QStringList boxesGroup;
            int colorIndex = 0;
            for (const ColorSpec& color : spec.colors) {
                auto* check = new QCheckBox(color.name, group);
                // Cap width at the measured minimum (+ slack) so grid
                // columns cannot stretch past the available card width.
                if (measuredColorMinW > 0)
                    check->setMaximumWidth(measuredColorMinW + 24);
                QPixmap swatch(16, 16);
                swatch.fill(color.color);
                check->setIcon(QIcon(swatch));
                check->setChecked(excluded.contains(color.id));
                m_colorControls[spec.key].append(check);
                grid->addWidget(check, colorIndex / m_colorColumns,
                                colorIndex % m_colorColumns);
                ++colorIndex;
                boxesGroup.append(color.id);
            }
            // Absorb surplus width in a trailing empty column so used
            // columns stay at their minimum widths (never stretch past
            // the card edge when the scroll content is wider).
            grid->setColumnStretch(m_colorColumns, 1);
            groupLayout->addLayout(grid);
            control = group;
            for (QCheckBox* check : m_colorControls[spec.key]) {
                connect(check, &QCheckBox::toggled, this, [this, check](bool) {
                    const Entry* e = currentEntry();
                    if (!e)
                        return;
                    // Prevent excluding every colour: revert this toggle.
                    bool anyEligible = false;
                    for (const auto& pair : m_colorControls) {
                        for (QCheckBox* box : pair)
                            anyEligible = anyEligible || !box->isChecked();
                    }
                    if (!anyEligible) {
                        const QSignalBlocker blocker(check);
                        check->setChecked(false);
                        if (m_customWarning) {
                            m_customWarning->setText(
                                tr("At least one colour must remain enabled."));
                            m_customWarning->setVisible(true);
                        }
                        return;
                    }
                    if (m_customWarning)
                        m_customWarning->setVisible(false);
                    persistFromControls(*e);
                });
            }
            break;
        }
        }
        if (control)
            layout->addWidget(control);
        if (spec.type == SettingSpec::Type::Bool) {
            // Bool control itself is the keyed widget.
            m_controls.insert(spec.key, control);
        }
    }
    // Keep the scroll content's minimum height in sync with the rebuilt
    // controls so rows are never squeezed at small window sizes.
    updateDetailsLayout();
}

void ScreensaverPage::persistFromControls(const Entry& entry)
{
    auto renderer = ScreensaverRegistry::create(entry.rendererId);
    if (!renderer)
        return;
    QVariantMap config;
    for (const SettingSpec& spec : renderer->settingsSchema()) {
        switch (spec.type) {
        case SettingSpec::Type::Bool: {
            if (auto* check = qobject_cast<QCheckBox*>(m_controls.value(spec.key)))
                config.insert(spec.key, check->isChecked());
            break;
        }
        case SettingSpec::Type::Int: {
            if (auto* spin = qobject_cast<QSpinBox*>(
                    m_controls.value(spec.key + QStringLiteral("#spin"))))
                config.insert(spec.key, spin->value());
            break;
        }
        case SettingSpec::Type::Double: {
            if (auto* spin = qobject_cast<QDoubleSpinBox*>(
                    m_controls.value(spec.key + QStringLiteral("#spin"))))
                config.insert(spec.key, spin->value());
            break;
        }
        case SettingSpec::Type::Choice: {
            if (auto* combo = qobject_cast<QComboBox*>(
                    m_controls.value(spec.key + QStringLiteral("#combo"))))
                config.insert(spec.key, combo->currentData().toString());
            break;
        }
        case SettingSpec::Type::ColorExclusionList: {
            QStringList excluded;
            const QList<QCheckBox*> boxes = m_colorControls.value(spec.key);
            for (int i = 0; i < boxes.size() && i < spec.colors.size(); ++i) {
                if (boxes.at(i)->isChecked())
                    excluded.append(spec.colors.at(i).id);
            }
            config.insert(spec.key, excluded);
            break;
        }
        }
    }
    config = renderer->validateConfig(config);
    Settings* settings = m_app->settings();
    for (const SettingSpec& spec : renderer->settingsSchema())
        settings->setScreensaverValue(entry.entryId, spec.key, config.value(spec.key, spec.deflt));
    m_preview->setScreensaver(entry.rendererId, config, entry.assetDir);
}

void ScreensaverPage::updateActionStates()
{
    const bool running = m_controller && m_controller->isRunning();
    if (m_runButton)
        m_runButton->setEnabled(!running && currentEntry() != nullptr);
    if (m_importButton)
        m_importButton->setEnabled(!running);
    if (m_removeButton) {
        const Entry* entry = currentEntry();
        m_removeButton->setEnabled(!running && entry && entry->imported);
    }
    if (m_customBox)
        m_customBox->setEnabled(!running);
    if (m_list)
        m_list->setEnabled(!running);
    if (m_preview)
        m_preview->setPreviewEnabled(!running);
}

} // namespace kaeru
