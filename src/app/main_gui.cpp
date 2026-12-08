// Kaeru — Windows GUI entry point.
// A windowed executable cannot print to the console reliably, so commands
// typed against kaeru.exe are forwarded to the console companion
// (kaeru-cli.exe). GUI mode itself runs here.
#include "Application.h"
#include "CliParser.h"
#include "CommandRouter.h"
#include "Paths.h"
#include "core/Version.h"
#include "platform/Platform.h"
#include "platform/SingleInstance.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QJsonDocument>
#include <QMessageBox>
#include <QProcess>
#include <QTimer>

#include <cstdio>

#include <shobjidl.h>
#include <windows.h>

using namespace kaeru;

namespace {

// A GUI-subsystem executable has no console of its own. When it is invoked
// from cmd/PowerShell, attach to that console so `kaeru status` behaves like
// the console companion instead of silently swallowing its output.
void attachParentConsole()
{
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* stream = nullptr;
        freopen_s(&stream, "CONOUT$", "w", stdout);
        freopen_s(&stream, "CONOUT$", "w", stderr);
        freopen_s(&stream, "CONIN$", "r", stdin);
    }
}

int forwardToCli(const QStringList& args)
{
    const QString cli = QCoreApplication::applicationDirPath()
        + QStringLiteral("/kaeru-cli.exe");
    QProcess process;
    process.setProgram(cli);
    process.setArguments(args);
    // ForwardedChannels keeps the parent console attached, so `kaeru status`
    // prints in the user's terminal and returns the real exit code.
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.start();
    if (!process.waitForStarted(3000))
        return 4;
    process.waitForFinished(-1);
    return process.exitStatus() == QProcess::NormalExit ? process.exitCode() : 4;
}

ControlReply handleCommand(Application* app, MainWindow* window, const QString& command,
                           const QStringList& operands, const QVariantMap& options)
{
    CommandRouter router(app);
    ControlReply reply;

    const auto fromResult = [&reply](const CommandResult& result, bool preferData) {
        reply.ok = result.ok;
        reply.exitCode = result.exitCode;
        reply.output = preferData && !result.data.isEmpty()
            ? QString::fromUtf8(
                  QJsonDocument::fromVariant(result.data).toJson(QJsonDocument::Compact))
            : result.message;
        if (!reply.ok && reply.output.isEmpty())
            reply.output = QStringLiteral("ERROR: command failed");
    };

    if (command == QStringLiteral("__version__")) {
        reply.ok = true;
        reply.output = applicationVersion();
        return reply;
    }
    if (command == QStringLiteral("__activate__")) {
        if (window)
            window->showWindow();
        reply.ok = true;
        return reply;
    }
    if (command == QStringLiteral("status")) {
        const bool asJson = options.value(QStringLiteral("json")).toBool();
        fromResult(router.status(asJson), asJson);
        return reply;
    }
    if (command == QStringLiteral("diagnostics")) {
        const bool asJson = options.value(QStringLiteral("json")).toBool();
        fromResult(router.diagnostics(asJson), asJson);
        return reply;
    }
    if (command == QStringLiteral("awake")) {
        const QString verb = operands.isEmpty() ? QString() : operands.first();
        if (verb == QStringLiteral("on")) {
            fromResult(router.awakeOn(options), false);
            return reply;
        }
        if (verb == QStringLiteral("indefinite")) {
            app->awakeIndefinite(QString());
            reply.ok = true;
            reply.output = QStringLiteral("Keep Awake: on (until turned off)");
            return reply;
        }
        if (verb == QStringLiteral("off")) {
            fromResult(router.awakeOff(), false);
            return reply;
        }
        reply.exitCode = 2;
        reply.output = QStringLiteral(
            "usage: kaeru awake on --duration 30m --mode system|display|both\n"
            "       kaeru awake indefinite\n"
            "       kaeru awake off");
        return reply;
    }
    if (command == QStringLiteral("open")) {
        if (window)
            window->showWindow();
        reply.ok = true;
        return reply;
    }
    if (command == QStringLiteral("quit")) {
        app->prepareQuit();
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
        reply.ok = true;
        return reply;
    }
    if (command == QStringLiteral("focus") || command == QStringLiteral("work")
        || command == QStringLiteral("export")
        || command == QStringLiteral("pause-all")) {
        reply.exitCode = 2;
        reply.output = QStringLiteral(
            "This feature is not part of Kaeru %1. This release focuses on "
            "dependable Keep Awake.")
                           .arg(applicationVersion());
        return reply;
    }

    reply.exitCode = 2;
    reply.output = QStringLiteral("ERROR: unknown command '%1'").arg(command);
    return reply;
}

} // namespace

int main(int argc, char* argv[])
{
    // Must be set before any window so the taskbar and notifications group
    // under Kaeru's identity.
    SetCurrentProcessExplicitAppUserModelID(L"io.github.kaeru.Kaeru");
    attachParentConsole();

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Kaeru"));
    QApplication::setOrganizationName(QStringLiteral("Kaeru"));
    QApplication::setOrganizationDomain(QStringLiteral("io.github.kaeru"));
    QApplication::setApplicationDisplayName(QStringLiteral("Kaeru"));
    QApplication::setApplicationVersion(applicationVersion());
    QApplication::setDesktopFileName(QStringLiteral(KAERU_APP_ID));
    QApplication::setQuitOnLastWindowClosed(false);

    QStringList rawArgs;
    for (int i = 1; i < argc; ++i)
        rawArgs << QString::fromLocal8Bit(argv[i]);

    const CliInvocation invocation = CliParser::parse(rawArgs);
    if (invocation.isUsageError()
        || invocation.mode == CliInvocation::Mode::Help
        || invocation.mode == CliInvocation::Mode::Version
        || invocation.mode == CliInvocation::Mode::Command) {
        // The console companion owns all textual output.
        return forwardToCli(rawArgs);
    }

    // The mutex must be won before Application creates platform objects and
    // before any window appears: a second launch only forwards activation.
    const auto instance = createSingleInstance();
    if (!instance->tryAcquire()) {
        // If an older Kaeru survived an upgrade, ask it to quit and take over
        // so About/CLI cannot silently report the old build's version.
        if (instance->takeOverIfOutdated(applicationVersion())) {
            // This process is now the primary instance; continue startup.
        } else {
            const QString running = instance->runningVersion();
            if (!running.isEmpty()
                && compareVersions(running, applicationVersion()) < 0) {
                if (invocation.mode != CliInvocation::Mode::GuiBackground) {
                    QMessageBox::warning(
                        nullptr, QObject::tr("Kaeru"),
                        QObject::tr("Kaeru %1 is still running and did not exit. "
                                    "Quit it and start Kaeru %2 again.")
                            .arg(running, applicationVersion()));
                }
                return 0;
            }
            // Plain `kaeru` activates the running window; `kaeru --background`
            // (for example a duplicate autostart) stays silent.
            if (invocation.mode != CliInvocation::Mode::GuiBackground) {
                if (!instance->activateExisting()) {
                    QMessageBox::warning(
                        nullptr, QObject::tr("Kaeru"),
                        QObject::tr("Kaeru is already running but is not responding."));
                }
            }
            return 0;
        }
    }

    Application kaeruApp(invocation.mode == CliInvocation::Mode::GuiBackground);

    MainWindow* windowPtr = nullptr;
    instance->setCommandHandler(
        [&kaeruApp, &windowPtr](const QString& command, const QStringList& operands,
                                const QVariantMap& options) {
            return handleCommand(&kaeruApp, windowPtr, command, operands, options);
        });

    if (invocation.awakeOnLogin)
        kaeruApp.awakeIndefinite(QStringLiteral("Keep awake (started at login)"));

    MainWindow window(&kaeruApp);
    windowPtr = &window;
    QObject::connect(instance.get(), &SingleInstance::activationRequested,
                     &window, &MainWindow::showWindow);

    if (invocation.mode == CliInvocation::Mode::GuiBackground)
        window.startHidden();
    else
        window.showWindow();

    return app.exec();
}
