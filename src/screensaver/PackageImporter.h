// Kaeru — declarative screensaver package model and secure importer.
// Packages are data-only ZIP archives (manifest.json + preview.png +
// optional resources/). Imported code can never execute: the manifest's
// renderer field must resolve to a compile-time allow-listed renderer, and
// every file is size-, path- and hash-validated before atomic installation
// into <baseDir>/<package-id>/. A valid hash proves integrity only, never
// trust; callers must not present imported packages as trusted.
#pragma once
#include <QMap>
#include <QString>
#include <QVariantMap>

namespace kaeru {

struct ScreensaverPackage {
    QString id;
    QString name;
    QString description;
    QString version;
    QString author;
    QString license;
    QString homepage;
    QString renderer;  // allow-listed renderer id
    QString minKaeruVersion;
    QString previewFile;  // always "preview.png" in format v1
    QVariantMap config;   // renderer-schema-validated defaults
    QMap<QString, QString> resources;  // logical name -> relative path
    QString installDir;                // empty for built-ins
    bool builtin = false;
};

class PackageImporter final {
public:
    // Hard limits (format v1). Streaming extraction enforces the same caps,
    // so a lying header cannot bypass them.
    static constexpr qint64 kMaxArchiveBytes = 5 * 1024 * 1024;
    static constexpr qint64 kMaxFileBytes = 2 * 1024 * 1024;
    static constexpr qint64 kMaxTotalBytes = 16 * 1024 * 1024;
    static constexpr int kMaxEntries = 64;
    static constexpr int kMaxImageDimension = 2048;
    static constexpr qint64 kMaxImagePixels = 4'000'000;
    static constexpr int kMaxPreviewDimension = 512;

    // Validates zipPath and atomically installs it under baseDir/<id>.
    // Returns the installed package on success; on failure returns an
    // empty package and sets *error (human-readable, no private data).
    static ScreensaverPackage validateAndInstall(const QString& zipPath, const QString& baseDir,
                                                 QString* error);

    // Lists valid installed packages under baseDir (invalid dirs skipped).
    static QList<ScreensaverPackage> installedPackages(const QString& baseDir);

    // Parses and validates <installDir>/manifest.json (+ hashes/preview).
    static bool loadInstalledPackage(const QString& installDir, ScreensaverPackage* package,
                                     QString* error);

    // Removes an imported package directory. Refuses built-in ids and any
    // path that is not a direct child of baseDir. Never touches other data.
    static bool removePackage(const QString& packageId, const QString& baseDir, QString* error);

    static bool isValidPackageId(const QString& id);
};

} // namespace kaeru
