#include "PackageImporter.h"
#include "ScreensaverRegistry.h"
#include "core/Version.h"

#include "quazip.h"
#include "quazipfile.h"
#include "quazipfileinfo.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUuid>

namespace kaeru {

namespace {

bool setError(QString* error, const QString& message)
{
    if (error)
        *error = message;
    return false;
}

bool isSafeComponent(const QString& part)
{
    if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String(".."))
        return false;
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9._-]+$"));
    return re.match(part).hasMatch();
}

// Relative ZIP path: forward slashes only, no absolute/drive/traversal.
bool isSafeRelativePath(const QString& name)
{
    if (name.isEmpty() || name.contains(QLatin1Char('\\')))
        return false;
    if (name.startsWith(QLatin1Char('/')))
        return false;
    if (name.size() >= 2 && name.at(1) == QLatin1Char(':'))  // drive letter
        return false;
    const QStringList parts = name.split(QLatin1Char('/'));
    for (const QString& part : parts) {
        if (!isSafeComponent(part))
            return false;
    }
    return true;
}

bool isExecutableName(const QString& name)
{
    static const QStringList kExt = { QStringLiteral(".exe"), QStringLiteral(".dll"),
                                      QStringLiteral(".so"), QStringLiteral(".dylib"),
                                      QStringLiteral(".sh"), QStringLiteral(".bat"),
                                      QStringLiteral(".cmd"), QStringLiteral(".ps1"),
                                      QStringLiteral(".js"), QStringLiteral(".py"),
                                      QStringLiteral(".scr"), QStringLiteral(".com"),
                                      QStringLiteral(".msi"), QStringLiteral(".jar"),
                                      QStringLiteral(".elf"), QStringLiteral(".bin") };
    const QString lower = name.toLower();
    for (const QString& ext : kExt) {
        if (lower.endsWith(ext))
            return true;
    }
    return false;
}

QString sha256Hex(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

// Recursively collects relative file paths (forward slashes) under dir.
// Returns false on symlinks or unreadable entries.
bool collectFiles(const QString& dir, QStringList* relative, QString* error)
{
    const QFileInfoList entries = QDir(dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const QFileInfo& info : entries) {
        if (info.isSymLink())
            return setError(error, QStringLiteral("Package contains a symbolic link."));
        const QString rel = QDir(dir).relativeFilePath(info.filePath())
                                .replace(QLatin1Char('\\'), QLatin1Char('/'));
        if (info.isDir()) {
            QStringList sub;
            if (!collectFiles(info.filePath(), &sub, error))
                return false;
            for (const QString& s : sub)
                relative->append(rel + QLatin1Char('/') + s);
        } else if (info.isFile()) {
            relative->append(rel);
        } else {
            return setError(error, QStringLiteral("Package contains a non-regular file."));
        }
    }
    return true;
}

QMap<QString, QString> hashFiles(const QString& dir, const QStringList& relative)
{
    QMap<QString, QString> hashes;
    for (const QString& rel : relative) {
        QFile f(dir + QLatin1Char('/') + rel);
        if (f.open(QIODevice::ReadOnly))
            hashes.insert(rel, sha256Hex(f.readAll()));
    }
    return hashes;
}

bool jsonString(const QJsonObject& obj, const QString& key, int maxLen, bool required,
                QString* out, QString* error)
{
    const QJsonValue v = obj.value(key);
    if (v.isUndefined() || v.isNull()) {
        if (required)
            return setError(error, QStringLiteral("Manifest is missing '%1'.").arg(key));
        *out = QString();
        return true;
    }
    if (!v.isString())
        return setError(error, QStringLiteral("Manifest field '%1' must be a string.").arg(key));
    const QString s = v.toString();
    if (s.size() > maxLen)
        return setError(error, QStringLiteral("Manifest field '%1' is too long.").arg(key));
    *out = s;
    return true;
}

bool validateThemeImage(const QString& path, int maxDimension, qint64 maxPixels, QString* error)
{
    QImageReader reader(path);
    const QSize size = reader.size();
    if (!size.isValid())
        return setError(error, QStringLiteral("Image '%1' cannot be read.").arg(QFileInfo(path).fileName()));
    if (size.width() > maxDimension || size.height() > maxDimension ||
        qint64(size.width()) * size.height() > maxPixels)
        return setError(error, QStringLiteral("Image '%1' is too large.").arg(QFileInfo(path).fileName()));
    if (reader.read().isNull())
        return setError(error, QStringLiteral("Image '%1' cannot be decoded.").arg(QFileInfo(path).fileName()));
    return true;
}

// Shared manifest validation used for both staging extraction and installed
// packages. `hashes` maps every file in dir (relative, '/'-separated) to its
// SHA-256 hex digest.
bool parseAndValidateManifest(const QString& dir, const QMap<QString, QString>& hashes,
                              ScreensaverPackage* package, QString* error)
{
    QFile manifestFile(dir + QStringLiteral("/manifest.json"));
    if (!manifestFile.open(QIODevice::ReadOnly))
        return setError(error, QStringLiteral("Package has no manifest.json."));
    const QByteArray manifestBytes = manifestFile.readAll();
    if (manifestBytes.size() > 64 * 1024)
        return setError(error, QStringLiteral("manifest.json is too large."));
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(manifestBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return setError(error, QStringLiteral("manifest.json is not valid JSON."));
    const QJsonObject obj = doc.object();

    ScreensaverPackage pkg;
    QList<int> dummyParts;
    QString format;
    if (!jsonString(obj, QStringLiteral("format"), 64, true, &format, error))
        return false;
    if (format != QLatin1String("kaeru-screensaver"))
        return setError(error, QStringLiteral("Unsupported package format."));
    const QJsonValue formatVersion = obj.value(QStringLiteral("formatVersion"));
    if (!formatVersion.isDouble() || formatVersion.toInt() != 1)
        return setError(error, QStringLiteral("Unsupported package formatVersion."));

    if (!jsonString(obj, QStringLiteral("id"), 70, true, &pkg.id, error) ||
        !PackageImporter::isValidPackageId(pkg.id))
        return setError(error, QStringLiteral("Invalid package id '%1'.").arg(pkg.id));
    if (ScreensaverRegistry::isBuiltinId(pkg.id) || pkg.id == QLatin1String("selected"))
        return setError(error, QStringLiteral("Package id '%1' is reserved.").arg(pkg.id));
    if (!jsonString(obj, QStringLiteral("name"), 120, true, &pkg.name, error) || pkg.name.isEmpty())
        return setError(error, QStringLiteral("Package name is empty."));
    if (!jsonString(obj, QStringLiteral("description"), 500, false, &pkg.description, error) ||
        !jsonString(obj, QStringLiteral("version"), 32, true, &pkg.version, error) ||
        pkg.version.isEmpty() || !versionParts(pkg.version, &dummyParts) ||
        !jsonString(obj, QStringLiteral("author"), 120, true, &pkg.author, error) ||
        pkg.author.isEmpty() ||
        !jsonString(obj, QStringLiteral("license"), 120, true, &pkg.license, error) ||
        pkg.license.isEmpty() ||
        !jsonString(obj, QStringLiteral("homepage"), 300, false, &pkg.homepage, error) ||
        !jsonString(obj, QStringLiteral("renderer"), 64, true, &pkg.renderer, error) ||
        !jsonString(obj, QStringLiteral("minKaeruVersion"), 32, true, &pkg.minKaeruVersion,
                    error) ||
        !jsonString(obj, QStringLiteral("preview"), 64, true, &pkg.previewFile, error))
        return false;

    if (!ScreensaverRegistry::isAllowedId(pkg.renderer))
        return setError(error, QStringLiteral("Unknown renderer '%1'.").arg(pkg.renderer));
    if (!versionParts(pkg.minKaeruVersion, &dummyParts))
        return setError(error, QStringLiteral("Invalid minKaeruVersion."));
    if (compareVersions(pkg.minKaeruVersion, applicationVersion()) > 0)
        return setError(error, QStringLiteral("Package requires Kaeru %1 or newer.")
                                   .arg(pkg.minKaeruVersion));
    if (pkg.previewFile != QLatin1String("preview.png"))
        return setError(error, QStringLiteral("Package preview must be preview.png."));

    // Config: keys must exist in the renderer schema; values type/range
    // checked strictly (imports must be well-formed, not merely repairable).
    auto renderer = ScreensaverRegistry::create(pkg.renderer);
    if (!renderer)
        return setError(error, QStringLiteral("Renderer '%1' is unavailable.").arg(pkg.renderer));
    const QList<SettingSpec> schema = renderer->settingsSchema();
    QMap<QString, SettingSpec> byKey;
    for (const SettingSpec& spec : schema)
        byKey.insert(spec.key, spec);

    QVariantMap config;
    if (obj.contains(QStringLiteral("config"))) {
        const QJsonValue cfg = obj.value(QStringLiteral("config"));
        if (!cfg.isObject())
            return setError(error, QStringLiteral("Manifest config must be an object."));
        const QJsonObject cfgObj = cfg.toObject();
        for (auto it = cfgObj.constBegin(); it != cfgObj.constEnd(); ++it) {
            const QString key = it.key();
            if (!byKey.contains(key))
                return setError(error, QStringLiteral("Unknown %1 setting '%2'.")
                                          .arg(pkg.renderer, key));
            const SettingSpec& spec = byKey[key];
            const QJsonValue v = it.value();
            switch (spec.type) {
            case SettingSpec::Type::Bool:
                if (!v.isBool())
                    return setError(error, QStringLiteral("Setting '%1' must be a boolean.").arg(key));
                config.insert(key, v.toBool());
                break;
            case SettingSpec::Type::Int: {
                if (!v.isDouble())
                    return setError(error, QStringLiteral("Setting '%1' must be a number.").arg(key));
                const double d = v.toDouble();
                if (d < spec.minValue || d > spec.maxValue)
                    return setError(error, QStringLiteral("Setting '%1' is out of range.").arg(key));
                config.insert(key, qint64(d));
                break;
            }
            case SettingSpec::Type::Double: {
                if (!v.isDouble())
                    return setError(error, QStringLiteral("Setting '%1' must be a number.").arg(key));
                const double d = v.toDouble();
                if (d < spec.minValue || d > spec.maxValue)
                    return setError(error, QStringLiteral("Setting '%1' is out of range.").arg(key));
                config.insert(key, d);
                break;
            }
            case SettingSpec::Type::Choice: {
                if (!v.isString())
                    return setError(error, QStringLiteral("Setting '%1' must be a string.").arg(key));
                bool known = false;
                for (const auto& opt : spec.options)
                    known = known || opt.first == v.toString();
                if (!known)
                    return setError(error, QStringLiteral("Setting '%1' has an unsupported value.").arg(key));
                config.insert(key, v.toString());
                break;
            }
            case SettingSpec::Type::ColorExclusionList: {
                if (!v.isArray())
                    return setError(error, QStringLiteral("Setting '%1' must be an array.").arg(key));
                QStringList ids;
                for (const QJsonValue& item : v.toArray()) {
                    if (!item.isString())
                        return setError(error, QStringLiteral("Setting '%1' entries must be strings.").arg(key));
                    bool known = false;
                    for (const ColorSpec& c : spec.colors)
                        known = known || c.id == item.toString();
                    if (!known)
                        return setError(error, QStringLiteral("Setting '%1' names an unknown colour.").arg(key));
                    if (!ids.contains(item.toString()))
                        ids.append(item.toString());
                }
                config.insert(key, ids);
                break;
            }
            }
        }
        pkg.config = renderer->validateConfig(config);
    } else {
        pkg.config = renderer->validateConfig(QVariantMap{});
    }

    // Resources: logical name -> safe path under resources/, file present.
    if (obj.contains(QStringLiteral("resources"))) {
        const QJsonValue res = obj.value(QStringLiteral("resources"));
        if (!res.isObject())
            return setError(error, QStringLiteral("Manifest resources must be an object."));
        static const QRegularExpression keyRe(QStringLiteral("^[a-z0-9][a-z0-9_-]*$"));
        const QJsonObject resObj = res.toObject();
        for (auto it = resObj.constBegin(); it != resObj.constEnd(); ++it) {
            if (!it.value().isString() || !keyRe.match(it.key()).hasMatch())
                return setError(error, QStringLiteral("Invalid resource declaration."));
            const QString rel = it.value().toString();
            if (!rel.startsWith(QStringLiteral("resources/")) || !isSafeRelativePath(rel) ||
                !hashes.contains(rel))
                return setError(error, QStringLiteral("Resource '%1' is missing or unsafe.").arg(it.key()));
            pkg.resources.insert(it.key(), rel);
        }
    }

    // Integrity: sha256 must cover every file except manifest.json itself.
    const QJsonValue sha = obj.value(QStringLiteral("sha256"));
    if (!sha.isObject())
        return setError(error, QStringLiteral("Manifest lacks sha256 integrity hashes."));
    QMap<QString, QString> declared;
    const QJsonObject shaObj = sha.toObject();
    for (auto it = shaObj.constBegin(); it != shaObj.constEnd(); ++it) {
        if (!it.value().isString())
            return setError(error, QStringLiteral("Invalid sha256 entry."));
        declared.insert(it.key(), it.value().toString().toLower());
    }
    for (auto it = hashes.constBegin(); it != hashes.constEnd(); ++it) {
        if (it.key() == QLatin1String("manifest.json"))
            continue;
        if (!declared.contains(it.key()) || declared.value(it.key()) != it.value())
            return setError(error, QStringLiteral("Integrity check failed for '%1'.").arg(it.key()));
    }
    for (const QString& key : declared.keys()) {
        if (key == QLatin1String("manifest.json") || !hashes.contains(key))
            return setError(error, QStringLiteral("Manifest hashes unknown file '%1'.").arg(key));
    }

    // Preview and resource media validation.
    if (!hashes.contains(QStringLiteral("preview.png")))
        return setError(error, QStringLiteral("Package lacks preview.png."));
    if (!validateThemeImage(dir + QStringLiteral("/preview.png"),
                            PackageImporter::kMaxPreviewDimension,
                            qint64(PackageImporter::kMaxPreviewDimension) *
                                PackageImporter::kMaxPreviewDimension,
                            error))
        return false;
    for (const QString& rel : pkg.resources.values()) {
        const QString lower = rel.toLower();
        if (lower.endsWith(QStringLiteral(".png")) || lower.endsWith(QStringLiteral(".jpg")) ||
            lower.endsWith(QStringLiteral(".jpeg"))) {
            if (!validateThemeImage(dir + QLatin1Char('/') + rel,
                                    PackageImporter::kMaxImageDimension,
                                    PackageImporter::kMaxImagePixels, error))
                return false;
        } else if (lower.endsWith(QStringLiteral(".json"))) {
            QFile f(dir + QLatin1Char('/') + rel);
            if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024 ||
                QJsonDocument::fromJson(f.readAll()).isNull())
                return setError(error, QStringLiteral("Resource '%1' is not valid JSON.").arg(rel));
        } else {
            return setError(error, QStringLiteral("Unsupported resource type '%1'.").arg(rel));
        }
    }

    pkg.installDir = dir;
    *package = pkg;
    return true;
}

struct StagingGuard {
    QString path;
    bool committed = false;
    ~StagingGuard()
    {
        if (!committed && !path.isEmpty())
            QDir(path).removeRecursively();
    }
};

} // namespace

bool PackageImporter::isValidPackageId(const QString& id)
{
    if (id.size() < 3 || id.size() > 70 || id.startsWith(QLatin1Char('.')) ||
        id.endsWith(QLatin1Char('.')))
        return false;
    static const QRegularExpression re(QStringLiteral("^[a-z0-9][a-z0-9._-]*$"));
    return re.match(id).hasMatch();
}

ScreensaverPackage PackageImporter::validateAndInstall(const QString& zipPath,
                                                       const QString& baseDir, QString* error)
{
    const ScreensaverPackage empty;
    const QFileInfo zipInfo(zipPath);
    if (!zipInfo.isFile())
        return (setError(error, QStringLiteral("Package file not found.")), empty);
    if (zipInfo.size() > kMaxArchiveBytes)
        return (setError(error, QStringLiteral("Package archive is too large.")), empty);
    QDir().mkpath(baseDir);

    QuaZip zip(zipPath);
    if (!zip.open(QuaZip::mdUnzip))
        return (setError(error, QStringLiteral("Cannot open package archive.")), empty);

    const QString stagingName =
        QStringLiteral(".staging-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString stagingPath = QDir(baseDir).filePath(stagingName);
    StagingGuard guard{ stagingPath, false };
    if (!QDir().mkpath(stagingPath))
        return (setError(error, QStringLiteral("Cannot create staging directory.")), empty);

    QStringList entryNames;
    QSet<QString> seenLower;
    qint64 totalBytes = 0;
    int entryCount = 0;

    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        QuaZipFileInfo64 info;
        if (!zip.getCurrentFileInfo(&info))
            return (setError(error, QStringLiteral("Cannot read archive entry info.")), empty);
        const QString name = info.name;
        if (++entryCount > kMaxEntries)
            return (setError(error, QStringLiteral("Package has too many entries.")), empty);
        if (info.method != 0 && info.method != 8)
            return (setError(error, QStringLiteral("Unsupported compression in package.")), empty);
        if (info.flags & 0x1)
            return (setError(error, QStringLiteral("Encrypted package entries are not supported.")), empty);
        const quint32 unixMode = info.externalAttr >> 16;
        if ((unixMode & 0xF000) == 0xA000)
            return (setError(error, QStringLiteral("Package contains a symbolic link.")), empty);
        if (seenLower.contains(name.toLower()))
            return (setError(error, QStringLiteral("Package contains a duplicate entry.")), empty);
        seenLower.insert(name.toLower());

        const bool isDirEntry = name.endsWith(QLatin1Char('/'));
        const QString cleanName = isDirEntry ? name.left(name.size() - 1) : name;
        if (isDirEntry) {
            if (cleanName != QLatin1String("resources") && !isSafeRelativePath(cleanName))
                return (setError(error, QStringLiteral("Unsafe path in package.")), empty);
            continue;
        }
        if (!isSafeRelativePath(cleanName) || isExecutableName(cleanName))
            return (setError(error, QStringLiteral("Unsafe or unsupported entry '%1'.").arg(name)), empty);
        const bool allowed = cleanName == QLatin1String("manifest.json") ||
                             cleanName == QLatin1String("preview.png") ||
                             (cleanName.startsWith(QStringLiteral("resources/")) &&
                              cleanName.count(QLatin1Char('/')) <= 2);
        if (!allowed)
            return (setError(error, QStringLiteral("Unexpected entry '%1' in package.").arg(name)), empty);
        if (qint64(info.uncompressedSize) > kMaxFileBytes)
            return (setError(error, QStringLiteral("Package entry '%1' is too large.").arg(name)), empty);
        if (info.compressedSize > 0 &&
            qint64(info.uncompressedSize) > qint64(info.compressedSize) * 500 + 64 * 1024)
            return (setError(error, QStringLiteral("Package entry '%1' looks like a decompression bomb.").arg(name)), empty);

        QuaZipFile entry(&zip);
        if (!entry.open(QIODevice::ReadOnly))
            return (setError(error, QStringLiteral("Cannot open archive entry '%1'.").arg(name)), empty);
        const QString targetPath = stagingPath + QLatin1Char('/') + cleanName;
        QDir().mkpath(QFileInfo(targetPath).absolutePath());
        QFile out(targetPath);
        if (!out.open(QIODevice::WriteOnly))
            return (setError(error, QStringLiteral("Cannot extract package entry.")), empty);
        qint64 fileBytes = 0;
        while (true) {
            const QByteArray chunk = entry.read(64 * 1024);
            if (chunk.isEmpty())
                break;
            fileBytes += chunk.size();
            totalBytes += chunk.size();
            if (fileBytes > kMaxFileBytes || totalBytes > kMaxTotalBytes)
                return (setError(error, QStringLiteral("Package exceeds size limits.")), empty);
            out.write(chunk);
        }
        if (qint64(info.uncompressedSize) > 0 && fileBytes != qint64(info.uncompressedSize))
            return (setError(error, QStringLiteral("Truncated archive entry '%1'.").arg(name)), empty);
        entry.close();
        out.close();
        entryNames.append(cleanName);
    }
    zip.close();

    if (!entryNames.contains(QStringLiteral("manifest.json")))
        return (setError(error, QStringLiteral("Package has no manifest.json.")), empty);

    QStringList files;
    if (!collectFiles(stagingPath, &files, error))
        return empty;
    const QMap<QString, QString> hashes = hashFiles(stagingPath, files);
    ScreensaverPackage package;
    if (!parseAndValidateManifest(stagingPath, hashes, &package, error))
        return empty;
    package.installDir = QDir(baseDir).filePath(package.id);

    const QString finalPath = QDir(baseDir).filePath(package.id);
    if (QFileInfo::exists(finalPath))
        return (setError(error, QStringLiteral("A package with id '%1' is already installed. "
                                                "Remove it before importing this version.")
                                .arg(package.id)),
                empty);

    if (!QDir(baseDir).rename(stagingName, package.id))
        return (setError(error, QStringLiteral("Cannot install package.")), empty);
    guard.committed = true;
    // Installed directory is the final path now (QDir::rename moved it).
    package.installDir = finalPath;
    return package;
}

bool PackageImporter::loadInstalledPackage(const QString& installDir, ScreensaverPackage* package,
                                           QString* error)
{
    QStringList files;
    if (!collectFiles(installDir, &files, error))
        return false;
    const QMap<QString, QString> hashes = hashFiles(installDir, files);
    return parseAndValidateManifest(installDir, hashes, package, error);
}

QList<ScreensaverPackage> PackageImporter::installedPackages(const QString& baseDir)
{
    QList<ScreensaverPackage> result;
    const QFileInfoList dirs = QDir(baseDir).entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo& dirInfo : dirs) {
        if (dirInfo.fileName().startsWith(QLatin1Char('.')))
            continue;
        ScreensaverPackage pkg;
        QString error;
        if (loadInstalledPackage(dirInfo.filePath(), &pkg, &error))
            result.append(pkg);
    }
    return result;
}

bool PackageImporter::removePackage(const QString& packageId, const QString& baseDir,
                                    QString* error)
{
    if (!isValidPackageId(packageId) || ScreensaverRegistry::isBuiltinId(packageId) ||
        packageId == QLatin1String("selected"))
        return setError(error, QStringLiteral("Refusing to remove a built-in or invalid id."));
    const QString target = QDir(baseDir).filePath(packageId);
    const QFileInfo info(target);
    if (!info.isDir() || info.isSymLink())
        return setError(error, QStringLiteral("Installed package not found."));
    const QString canonicalBase = QFileInfo(baseDir).canonicalFilePath();
    const QString canonicalTarget = info.canonicalFilePath();
    if (canonicalBase.isEmpty() || canonicalTarget.isEmpty() ||
        QFileInfo(canonicalTarget).absolutePath() != canonicalBase)
        return setError(error, QStringLiteral("Refusing to remove a path outside the package directory."));
    if (!QDir(canonicalTarget).removeRecursively())
        return setError(error, QStringLiteral("Cannot remove package directory."));
    return true;
}

} // namespace kaeru
