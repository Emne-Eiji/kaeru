cmake_minimum_required(VERSION 3.16)
project(kaeru VERSION 0.3.2 LANGUAGES C CXX DESCRIPTION "Kaeru - dependable keep awake utility")

if(WIN32)
  enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(KAERU_APP_ID "io.github.kaeru.Kaeru")
add_compile_definitions(KAERU_APP_ID="${KAERU_APP_ID}")
add_compile_definitions(KAERU_VERSION="${PROJECT_VERSION}")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Sql Test)
if(WIN32 AND Qt6_VERSION VERSION_LESS 6.5)
  # QStyleHints::colorScheme()/colorSchemeChanged() track the Windows
  # personalisation setting; see docs/decisions/ADR-009-windows-qt-floor.md.
  message(FATAL_ERROR
    "The Windows build requires Qt 6.5 or newer (found ${Qt6_VERSION}). "
    "The Linux build keeps the Qt 6.2 floor.")
endif()
if(NOT WIN32)
  # QtDBus does not exist on Windows; the port uses a local socket instead.
  find_package(Qt6 REQUIRED COMPONENTS DBus)
endif()

# ---- core library (no DBus/SQL/Widgets) ----
add_library(kaeru_core STATIC
  src/core/Types.cpp
  src/core/Clock.cpp
  src/core/Duration.cpp
  src/core/InhibitionRegistry.cpp
  src/core/InhibitionCoordinator.cpp
  src/core/InhibitionBackend.cpp
  src/core/FakeInhibitionBackend.cpp
  src/core/ManualAwakeSession.cpp
  src/core/TimerEngine.cpp
  src/core/FocusController.cpp
  src/core/CapabilityRegistry.cpp
  src/core/AppState.cpp
  src/core/AwakeDuration.cpp
)
target_include_directories(kaeru_core PUBLIC src)
target_link_libraries(kaeru_core PUBLIC Qt6::Core)

# ---- storage library ----
add_library(kaeru_storage STATIC
  src/storage/Database.cpp
  src/storage/Migrations.cpp
  src/storage/ProjectRepository.cpp
  src/storage/SessionRepository.cpp
  src/storage/CsvExport.cpp
)
target_link_libraries(kaeru_storage PUBLIC Qt6::Core Qt6::Sql kaeru_core)

# ---- platform library (one implementation per OS, selected here) ----
add_library(kaeru_platform STATIC)

# The shared interfaces carry Q_OBJECT/signals; listing the headers as target
# sources lets AUTOMOC generate their meta-object code in this library.
target_sources(kaeru_platform PRIVATE
  src/platform/AutostartBackend.h
  src/platform/ColorScheme.h
  src/platform/LockMonitor.h
  src/platform/Notifications.h
  src/platform/Platform.h
  src/platform/PowerMonitor.h
  src/platform/SingleInstance.h
  src/platform/ThemeWatcher.h
)
if(WIN32)
  target_sources(kaeru_platform PRIVATE
    src/platform/windows/Platform.cpp
    src/platform/windows/WindowsInhibitBackend.cpp
    src/platform/windows/WindowsPowerMonitor.cpp
    src/platform/windows/WindowsLockMonitor.cpp
    src/platform/windows/WindowsAutostartBackend.cpp
    src/platform/windows/WindowsNotifications.cpp
    src/platform/windows/WindowsSingleInstance.cpp
    src/platform/windows/WindowsThemeWatcher.cpp
  )
  target_link_libraries(kaeru_platform
    PUBLIC Qt6::Core Qt6::Gui Qt6::Network kaeru_core
    PRIVATE wtsapi32 dwmapi powrprof user32)
  target_compile_definitions(kaeru_platform PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
else()
  target_sources(kaeru_platform PRIVATE
    src/platform/linux/Platform.cpp
    src/platform/linux/PortalInhibitBackend.cpp
    src/platform/linux/LogindInhibitBackend.cpp
    src/platform/linux/LogindPowerMonitor.cpp
    src/platform/linux/LogindLockMonitor.cpp
    src/platform/linux/FreeDesktopNotifications.cpp
    src/platform/linux/XdgAutostartBackend.cpp
    src/platform/linux/DBusSingleInstance.cpp
    src/platform/linux/PortalThemeWatcher.cpp
  )
  target_link_libraries(kaeru_platform PUBLIC Qt6::Core Qt6::DBus kaeru_core)
endif()

# ---- vendored QuaZip 1.4 (screensaver package ZIP reading, ADR-010) ----
# JlCompress/quagzipfile/quazipdir are intentionally not vendored: package
# extraction is done by PackageImporter's own validating code only.
find_package(ZLIB QUIET)
if(NOT ZLIB_FOUND AND WIN32)
  # MinGW-Builds keeps zlib headers/libs in its sysroot subdirectory,
  # which FindZLIB does not search by default.
  get_filename_component(_kaeruMingwBin "${CMAKE_CXX_COMPILER}" DIRECTORY)
  find_path(KAERU_ZLIB_INCLUDE_DIR zlib.h
    HINTS "${_kaeruMingwBin}/../x86_64-w64-mingw32/include")
  find_library(KAERU_ZLIB_LIBRARY NAMES z libz
    HINTS "${_kaeruMingwBin}/../x86_64-w64-mingw32/lib")
  if(KAERU_ZLIB_INCLUDE_DIR AND KAERU_ZLIB_LIBRARY)
    add_library(ZLIB::ZLIB UNKNOWN IMPORTED)
    set_target_properties(ZLIB::ZLIB PROPERTIES
      INTERFACE_INCLUDE_DIRECTORIES "${KAERU_ZLIB_INCLUDE_DIR}"
      IMPORTED_LOCATION "${KAERU_ZLIB_LIBRARY}")
    set(ZLIB_FOUND TRUE)
  endif()
endif()
if(NOT ZLIB_FOUND)
  message(FATAL_ERROR "zlib is required for QuaZip (ADR-010). Install zlib development files.")
endif()
add_library(kaeru_quazip STATIC
  third_party/quazip/qioapi.cpp
  third_party/quazip/quaadler32.cpp
  third_party/quazip/quachecksum32.cpp
  third_party/quazip/quacrc32.cpp
  third_party/quazip/quaziodevice.cpp
  third_party/quazip/quazip.cpp
  third_party/quazip/quazipfile.cpp
  third_party/quazip/quazipfileinfo.cpp
  third_party/quazip/quazipnewinfo.cpp
  third_party/quazip/unzip.c
  third_party/quazip/zip.c
)
target_include_directories(kaeru_quazip PUBLIC third_party/quazip)
target_compile_definitions(kaeru_quazip PUBLIC QUAZIP_STATIC)
target_link_libraries(kaeru_quazip PUBLIC Qt6::Core ZLIB::ZLIB)

# ---- screensaver library (renderers + package importer; QtGui only) ----
add_library(kaeru_screensaver STATIC
  src/screensaver/ColorShiftRenderer.cpp
  src/screensaver/NeonHorizonRenderer.cpp
  src/screensaver/NeonPlaceholders.cpp
  src/screensaver/PackageImporter.cpp
  src/screensaver/ScreensaverRegistry.cpp
)
target_link_libraries(kaeru_screensaver PUBLIC Qt6::Gui kaeru_core kaeru_quazip)

# ---- app library (shared by GUI + CLI) ----
add_library(kaeru_app STATIC
  src/app/Application.cpp
  src/app/CommandRouter.cpp
  src/app/CliParser.cpp
  src/app/Paths.cpp
  src/app/RecoveryManager.cpp
  src/app/Settings.cpp
  src/app/WorkSessionManager.cpp
  src/app/UpdateChecker.cpp
)
if(NOT WIN32)
  # D-Bus control service is the Linux single-instance IPC surface.
  target_sources(kaeru_app PRIVATE src/app/ControlService.cpp)
  target_link_libraries(kaeru_app PUBLIC Qt6::DBus)
endif()
target_link_libraries(kaeru_app PUBLIC Qt6::Core Qt6::Network kaeru_core kaeru_platform kaeru_storage)

# ---- UI library ----
add_library(kaeru_ui STATIC
  src/ui/MainWindow.cpp
  src/ui/Theme.cpp
  src/ui/Icons.cpp
  src/ui/TrayController.cpp
  src/ui/CustomDurationDialog.cpp
  src/ui/WindowGeometry.h
  src/ui/widgets/StatusBadge.cpp
  src/ui/pages/OverviewPage.cpp
  src/ui/pages/ScreensaverPage.cpp
  src/ui/screensaver/ScreensaverController.cpp
  src/ui/screensaver/ScreensaverHost.cpp
  src/ui/screensaver/ScreensaverPreview.cpp
  src/ui/pages/FocusPage.cpp
  src/ui/pages/WorkLogPage.cpp
  src/ui/pages/ReportsPage.cpp
  src/ui/pages/SettingsPage.cpp
  src/ui/pages/DiagnosticsPage.cpp
  src/ui/pages/AboutPage.cpp
)
if(WIN32)
  target_sources(kaeru_ui PRIVATE src/platform/windows/WindowAppearance.cpp)
  target_link_libraries(kaeru_ui PRIVATE dwmapi)
else()
  target_sources(kaeru_ui PRIVATE src/platform/linux/WindowAppearance.cpp)
endif()
target_link_libraries(kaeru_ui PUBLIC Qt6::Widgets Qt6::Gui kaeru_app kaeru_screensaver)

# ---- main executable ----
# Embedded UI icons use the supplied PNG raster variants: the original SVGs
# are installed for desktop integration, but Qt 6.2's SVG renderer mis-paints
# the focused frog (black face). PNGs guarantee identical artwork everywhere.
set(KAERU_FROG_PNGS)
foreach(px 16 24 32 48 64 128 256)
  foreach(state awake focused sleep)
    list(APPEND KAERU_FROG_PNGS resources/icons/frog/png/${state}-${px}.png)
  endforeach()
endforeach()

qt_add_resources(kaeru_ui RESOURCES_PREFIX "/" PREFIX "/" BASE resources
  FILES
  ${KAERU_FROG_PNGS}
  resources/icons/check.png
  resources/icons/check-disabled.png
)

if(WIN32)
  # Compile the resource separately: CMake's RC rule passes target include
  # directories unquoted to windres, which breaks when the checkout path
  # contains spaces (a normal Windows situation). The custom command keeps
  # every path quoted and runs from the resource directory.
  set(KAERU_WIN_RC_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/kaeru_win_res.obj")
  string(REPLACE "." "," KAERU_VERSION_COMMA "${PROJECT_VERSION}")
  set(KAERU_VERSION_RC "${KAERU_VERSION_COMMA},0")
  # windres mangles -I paths that contain spaces, so the version travels as
  # preprocessor definitions instead of a generated header.
  add_custom_command(
    OUTPUT "${KAERU_WIN_RC_OBJECT}"
    COMMAND "${CMAKE_RC_COMPILER}" -O coff
            -DKAERU_VERSION_RC=${KAERU_VERSION_RC}
            -DKAERU_VERSION_NUMBER=${PROJECT_VERSION}
            -i kaeru.rc -o "${KAERU_WIN_RC_OBJECT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources/windows"
    DEPENDS
      resources/windows/kaeru.rc
      resources/windows/kaeru.ico
      resources/windows/kaeru.manifest
    VERBATIM)
  add_custom_target(kaeru_windows_resources DEPENDS "${KAERU_WIN_RC_OBJECT}")

  qt_add_executable(kaeru WIN32 src/app/main_gui.cpp)
  add_dependencies(kaeru kaeru_windows_resources)
  target_link_libraries(kaeru PRIVATE kaeru_ui Qt6::Widgets shell32 "${KAERU_WIN_RC_OBJECT}")

  # Console companion: no Qt GUI, so it can print and return exit codes.
  add_executable(kaeru-cli src/app/main_cli.cpp)
  target_link_libraries(kaeru-cli PRIVATE kaeru_app kaeru_platform Qt6::Core)
else()
  add_executable(kaeru src/app/main.cpp)
  target_link_libraries(kaeru PRIVATE kaeru_ui Qt6::Widgets Qt6::DBus)
endif()

# ---- unit tests ----
enable_testing()
if(WIN32)
  # The suite runs with QT_QPA_PLATFORM=offscreen, inherited from the Linux
  # test configuration. Windows Qt ships the plugin but windeployqt does not
  # copy it for GUI apps, so place it beside the tests.
  get_target_property(KAERU_QOFFSCREEN_PLUGIN Qt6::QOffscreenIntegrationPlugin IMPORTED_LOCATION_RELEASE)
  if(NOT KAERU_QOFFSCREEN_PLUGIN)
    get_target_property(KAERU_QOFFSCREEN_PLUGIN Qt6::QOffscreenIntegrationPlugin IMPORTED_LOCATION)
  endif()
  if(KAERU_QOFFSCREEN_PLUGIN)
    file(COPY "${KAERU_QOFFSCREEN_PLUGIN}" DESTINATION "${CMAKE_BINARY_DIR}/platforms")
  endif()
endif()
set(KAERU_TESTS clocks registry coordinator timerengine focus worklog storage csv cliparser notify workmanager reports traystate manualawake icons awakeduration settings updates theme windowgeometry version singleinstance screensaver neon package screensaverhost)
if(WIN32)
  list(APPEND KAERU_TESTS autostart)
endif()
foreach(t IN ITEMS ${KAERU_TESTS})
  add_executable(test_${t} tests/unit/test_${t}.cpp)
  if(t STREQUAL "version")
    # Ensure the single version helper matches the configured project version.
    target_link_libraries(test_${t} PRIVATE kaeru_core Qt6::Test)
    target_compile_definitions(test_version PRIVATE
      KAERU_TEST_EXPECTED_VERSION="${PROJECT_VERSION}")
  elseif(t STREQUAL "singleinstance")
    # The takeover guard is header-only but uses the platform interface and
    # the shared app-provided path helpers.
    target_link_libraries(test_${t} PRIVATE kaeru_platform kaeru_app Qt6::Test)
  elseif(t STREQUAL "autostart")
    # Registry/autostart tests need the platform adapter, not the whole UI.
    target_link_libraries(test_${t} PRIVATE kaeru_platform Qt6::Test)
  elseif(t STREQUAL "screensaver" OR t STREQUAL "neon" OR t STREQUAL "package")
    target_link_libraries(test_${t} PRIVATE kaeru_screensaver Qt6::Test)
  elseif(t STREQUAL "screensaverhost")
    target_link_libraries(test_${t} PRIVATE kaeru_ui kaeru_app kaeru_screensaver Qt6::Test)
  else()
    target_link_libraries(test_${t} PRIVATE kaeru_app kaeru_ui Qt6::Test)
  endif()
  add_test(NAME test_${t} COMMAND test_${t})
  set_tests_properties(test_${t} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KAERU_TEST_MODE=1")
endforeach()

if(WIN32)
  install(TARGETS kaeru kaeru-cli RUNTIME DESTINATION .)
  install(FILES README-Windows.md README.md LICENSE THIRD_PARTY_NOTICES.md DESTINATION .)
  install(FILES scripts/deploy-windows.ps1 scripts/build-installer.ps1 DESTINATION scripts)
else()
install(TARGETS kaeru RUNTIME DESTINATION bin)
install(FILES resources/io.github.kaeru.Kaeru.desktop DESTINATION share/applications RENAME io.github.kaeru.Kaeru.desktop)
install(FILES resources/io.github.kaeru.Kaeru.metainfo.xml DESTINATION share/metainfo RENAME io.github.kaeru.Kaeru.metainfo.xml)
install(FILES README.md DESTINATION share/doc/kaeru)
install(FILES kaeru.1 DESTINATION share/man/man1)
install(FILES LICENSE DESTINATION share/doc/kaeru)

# Official frog icon identity (ADR-008): scalable SVGs + raster fallbacks
# for panels that lack SVG support.
install(FILES resources/icons/frog/awake.svg
  DESTINATION share/icons/hicolor/scalable/apps
  RENAME io.github.kaeru.Kaeru.svg)

install(FILES resources/icons/frog/focused.svg
  DESTINATION share/icons/hicolor/scalable/apps
  RENAME io.github.kaeru.Kaeru.focused.svg)
install(FILES resources/icons/frog/sleep.svg
  DESTINATION share/icons/hicolor/scalable/apps
  RENAME io.github.kaeru.Kaeru.sleep.svg)
foreach(px 16 24 32 48 64 128 256)
  foreach(state awake focused sleep)
    install(FILES resources/icons/frog/png/${state}-${px}.png
      DESTINATION share/icons/hicolor/${px}x${px}/apps
      RENAME io.github.kaeru.Kaeru-${state}.png)
  endforeach()
endforeach()
endif()
