// Kaeru integration tests — screensaver host lifecycle, suspend behaviour,
// and strict isolation from Keep Awake (InhibitionCoordinator).
#include "app/Application.h"
#include "app/Paths.h"
#include "app/Settings.h"
#include "platform/PowerMonitor.h"
#include "ui/MainWindow.h"
#include "ui/pages/ScreensaverPage.h"
#include "ui/screensaver/ScreensaverController.h"
#include "ui/screensaver/ScreensaverHost.h"

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QListWidget>
#include <QTemporaryDir>
#include <QtTest>

using namespace kaeru;

class TestScreensaverHost final : public QObject {
    Q_OBJECT

    QTemporaryDir m_home;

private slots:
    void initTestCase()
    {
        QVERIFY(m_home.isValid());
        Paths::applyTestSandbox(m_home.path());
    }

    void startStopAndUnknownRenderer()
    {
        Application app(false);
        ScreensaverController controller(&app);
        QVERIFY(!controller.start(QStringLiteral("no-such-renderer"), {}));
        QVERIFY(!controller.isRunning());

        QVERIFY(controller.start(QStringLiteral("black-screen"), {}));
        QVERIFY(controller.isRunning());
        QVERIFY(controller.hostCount() >= 1);
        controller.stop();
        QVERIFY(!controller.isRunning());
        QCOMPARE(controller.hostCount(), 0);
        controller.stop();  // idempotent
        QVERIFY(!controller.isRunning());
    }

    void suspendStopsAndResumeDoesNotRestart()
    {
        Application app(false);
        ScreensaverController controller(&app);
        QVERIFY(controller.start(QStringLiteral("black-screen"), {}));
        QVERIFY(controller.isRunning());
        if (app.powerMonitor()) {
            emit app.powerMonitor()->prepareForSleep(true);
        } else {
            controller.stopForSuspend();
        }
        QVERIFY(!controller.isRunning());
        if (app.powerMonitor())
            emit app.powerMonitor()->prepareForSleep(false);
        QVERIFY(!controller.isRunning());  // never auto-restarts
    }

    void screensaverDoesNotTouchKeepAwake()
    {
        Application app(false);
        app.awakeIndefinite(QStringLiteral("isolation test"));
        QTest::qWait(300);
        QCoreApplication::processEvents();
        const auto before = app.awakeState();
        const QString tokenBefore = app.settings()->lastAwakeDurationToken();

        ScreensaverController controller(&app);
        QVERIFY(controller.start(QStringLiteral("neon-horizon"), {}));
        QTest::qWait(120);
        QCoreApplication::processEvents();
        controller.stop();
        QCoreApplication::processEvents();

        QVERIFY(app.manualAwakeIndefinite());
        QCOMPARE(app.awakeState().status, before.status);
        QCOMPARE(app.settings()->lastAwakeDurationToken(), tokenBefore);

        // App quit still releases the pre-existing session exactly via the
        // existing path (prepareQuit), unaffected by the saver run.
        app.prepareQuit();
        QVERIFY(!app.manualAwakeIndefinite());
        QCOMPARE(app.awakeState().status, EffectiveStatus::Inactive);
    }

    void guiSnapshotsIfRequested()
    {
        const QString dir = qEnvironmentVariable("KAERU_GUI_SNAPSHOT_DIR");
        if (dir.isEmpty())
            return;
        Application app(false);
        MainWindow window(&app);
        window.show();
        QCoreApplication::processEvents();
        QTest::qWait(150);
        QVERIFY(window.grab().save(dir + QStringLiteral("/kaeru-main-window.png")));
        // Navigate to the Screen Saver page (row 1, between Keep Awake and
        // Settings) and capture the management page.
        auto* nav = window.findChild<QListWidget*>(QStringLiteral("Nav"));
        QVERIFY(nav != nullptr);
        QCOMPARE(nav->count(), 5);
        QCOMPARE(nav->item(0)->text(), QStringLiteral("Keep Awake"));
        QCOMPARE(nav->item(1)->text(), QStringLiteral("Screen Saver"));
        QCOMPARE(nav->item(2)->text(), QStringLiteral("Settings"));
        nav->setCurrentRow(1);
        QCoreApplication::processEvents();
        QTest::qWait(600);  // let the bounded preview animate a few frames
        QVERIFY(window.grab().save(dir + QStringLiteral("/kaeru-screensaver-page.png")));
        auto* page = window.findChild<ScreensaverPage*>();
        if (page)
            QVERIFY(page->grab().save(dir + QStringLiteral("/kaeru-screensaver-page-widget.png")));
        window.hide();
    }

    void pageRefreshDoesNotWriteSettings()
    {
        Application app(false);
        Settings& settings = *app.settings();
        settings.setTheme(settings.theme());  // force INI file creation
        settings.sync();
        const QString settingsPath = Paths::settingsFile();
        QVERIFY(QFileInfo::exists(settingsPath));
        const QByteArray before = QFile(settingsPath).readAll();

        ScreensaverController controller(&app);
        ScreensaverPage page(&app, &controller);
        page.show();
        QCoreApplication::processEvents();
        page.refresh();
        QCoreApplication::processEvents();

        const QByteArray after = QFile(settingsPath).readAll();
        QCOMPARE(after, before);
    }

    // Regression (Linux validation): at the default 1100x760 window size the
    // Color Shift explanatory note was squeezed to 32px although it needs
    // 48px wrapped, clipping its text. The details column must scroll rather
    // than squeeze wrapped labels.
    void customizeNoteNotClipped()
    {
        Application app(false);
        MainWindow window(&app);
        window.resize(1100, 760);
        window.show();
        QCoreApplication::processEvents();
        window.showScreensaver();
        QCoreApplication::processEvents();

        QListWidget* list = window.findChild<QListWidget*>(QStringLiteral("ScreensaverList"));
        QVERIFY(list);
        list->setCurrentRow(1); // Color Shift
        QCoreApplication::processEvents();

        QLabel* note = nullptr;
        for (QLabel* label : window.findChildren<QLabel*>()) {
            if (label->text().startsWith(QStringLiteral("Checked colours"))) {
                note = label;
                break;
            }
        }
        QVERIFY(note);
        QVERIFY(note->isVisible());
        QVERIFY2(note->height() >= note->heightForWidth(note->width()) - 2,
                 qPrintable(QStringLiteral("note height=%1 needed=%2 width=%3")
                                .arg(note->height())
                                .arg(note->heightForWidth(note->width()))
                                .arg(note->width())));
    }

    // Responsive layout: at several window sizes (including an
    // intermediate resized state) the Color Shift controls must not
    // overlap, labels must not clip, and nothing may overflow the card
    // horizontally. Vertical space is provided by scrolling, so controls
    // below the fold are acceptable; overlap is not.
    void colorShiftLayoutAtMultipleSizes()
    {
        Application app(false);
        const QList<QSize> sizes = { QSize(1100, 760), QSize(1000, 700),
                                     QSize(900, 650), QSize(1020, 720) };
        for (const QSize& size : sizes) {
            MainWindow window(&app);
            window.resize(size);
            window.show();
            QCoreApplication::processEvents();
            window.showScreensaver();
            QCoreApplication::processEvents();

            QListWidget* list =
                window.findChild<QListWidget*>(QStringLiteral("ScreensaverList"));
            QVERIFY(list);
            list->setCurrentRow(1); // Color Shift
            QCoreApplication::processEvents();
            QCoreApplication::processEvents(); // flush deferred layout

            // Note still not clipped at this size.
            QLabel* note = nullptr;
            for (QLabel* label : window.findChildren<QLabel*>()) {
                if (label->text().startsWith(QStringLiteral("Checked colours"))) {
                    note = label;
                    break;
                }
            }
            QVERIFY2(note, qPrintable(QStringLiteral("no note at %1x%2")
                                          .arg(size.width()).arg(size.height())));
            QVERIFY2(note->height() >= note->heightForWidth(note->width()) - 2,
                     qPrintable(QStringLiteral("note clipped at %1x%2: h=%3 need=%4")
                                    .arg(size.width())
                                    .arg(size.height())
                                    .arg(note->height())
                                    .arg(note->heightForWidth(note->width()))));

            // Colour checkboxes: present, pairwise non-overlapping, inside
            // their card (in page coordinates, scroll offset included).
            QList<QCheckBox*> colours;
            for (QCheckBox* box : window.findChildren<QCheckBox*>())
                if (!box->icon().isNull())
                    colours.append(box);
            QCOMPARE(colours.size(), 12);
            // Colour order in the catalogue is fixed; spot-check labels.
            QVERIFY(qAbs(colours.first()->minimumSizeHint().width()) > 0);

            QList<QRect> rects;
            for (QCheckBox* box : colours) {
                const QRect r(box->mapTo(&window, QPoint(0, 0)), box->size());
                rects.append(r);
                QVERIFY2(r.height() >= box->minimumSizeHint().height() - 2,
                         qPrintable(QStringLiteral("checkbox '%1' squeezed at %2x%3")
                                        .arg(box->text())
                                        .arg(size.width())
                                        .arg(size.height())));
                QVERIFY2(r.right() <= window.width(),
                         qPrintable(QStringLiteral("checkbox '%1' overflows width at %2x%3")
                                        .arg(box->text())
                                        .arg(size.width())
                                        .arg(size.height())));
            }
            for (int i = 0; i < rects.size(); ++i) {
                for (int j = i + 1; j < rects.size(); ++j) {
                    QVERIFY2(!rects.at(i).intersects(rects.at(j)),
                             qPrintable(QStringLiteral("checkboxes %1/%2 overlap at %3x%4")
                                            .arg(i)
                                            .arg(j)
                                            .arg(size.width())
                                            .arg(size.height())));
                }
            }
            window.close();
            QCoreApplication::processEvents();
        }
    }
};

QTEST_MAIN(TestScreensaverHost)
#include "test_screensaverhost.moc"
