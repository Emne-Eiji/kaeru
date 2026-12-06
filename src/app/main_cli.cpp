// Kaeru — Windows console companion.
// Commands are forwarded over the local control pipe to the running GUI, so
// GUI and CLI share the same command handlers and state.
#include "CliParser.h"
#include "Paths.h"
#include "core/Version.h"
#include "platform/Platform.h"
#include "platform/SingleInstance.h"

#include <QCoreApplication>

#include <iostream>

#include <windows.h>

using namespace kaeru;

static void printHelp()
{
    std::cout << "Kaeru — dependable keep awake for your desktop\n\n"
                 "Usage:\n"
                 "  kaeru-cli status [--json]       show current Keep Awake status\n"
                 "  kaeru-cli awake on --duration 30m --mode system|display|both\n"
                 "  kaeru-cli awake indefinite      keep awake until turned off\n"
                 "  kaeru-cli awake off             turn off now\n"
                 "  kaeru-cli diagnostics [--json]  capability and backend details\n"
                 "  kaeru-cli open | quit           show the window / quit a running Kaeru\n\n"
                 "Start the app with kaeru.exe (or kaeru.exe --background).\n"
                 "Durations accept 90s, 30m, 1h30m. Choosing a new duration replaces\n"
                 "the current request. Exit codes: 0 ok, 2 usage, 3 not running,\n"
                 "4 failed, 5 denied.\n";
}

int main(int argc, char* argv[])
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    const QString testHome = qEnvironmentVariable("KAERU_TEST_HOME");
    if (!testHome.isEmpty())
        Paths::applyTestSandbox(testHome);

    QStringList rawArgs;
    for (int i = 1; i < argc; ++i)
        rawArgs << QString::fromLocal8Bit(argv[i]);

    const CliInvocation invocation = CliParser::parse(rawArgs);
    if (invocation.isUsageError()) {
        std::cerr << "kaeru: " << invocation.error.toStdString() << "\n";
        std::cerr << "Try 'kaeru-cli --help'.\n";
        return 2;
    }
    if (invocation.mode == CliInvocation::Mode::Help) {
        printHelp();
        return 0;
    }
    if (invocation.mode == CliInvocation::Mode::Version) {
        std::cout << "kaeru " << applicationVersion().toStdString()
                  << " (app id " << KAERU_APP_ID << ")\n";
        return 0;
    }
    if (invocation.mode != CliInvocation::Mode::Command) {
        // A console binary never starts the GUI silently; be explicit.
        std::cerr << "This is the console companion. Start kaeru.exe to use the app.\n";
        return 2;
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Kaeru"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("io.github.kaeru"));

    const auto instance = createSingleInstance();

    if (invocation.command == QStringLiteral("open")) {
        return instance->activateExisting() ? 0 : 3;
    }

    ControlReply reply;
    if (!instance->sendCommand(invocation.command, invocation.operands,
                               invocation.options, &reply)) {
        std::cout << "Kaeru is not running. Start it with: kaeru.exe --background\n";
        return 3;
    }
    if (!reply.output.isEmpty())
        std::cout << reply.output.toStdString() << "\n";
    return reply.exitCode;
}
