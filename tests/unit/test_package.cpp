// Kaeru unit tests — declarative screensaver package import security.
// Archives are crafted in-test (QuaZip writer for well-formed cases, a
// minimal raw ZIP writer for symlink/duplicate cases the writer cannot
// produce). Every rejection must leave no staging residue and must not
// disturb previously installed packages.
#include "screensaver/PackageImporter.h"
#include "screensaver/ScreensaverRegistry.h"

#include "quazip.h"
#include "quazipfile.h"
#include "quazipnewinfo.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace kaeru;

namespace {

QByteArray pngBytes(int w = 64, int h = 64)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(QColor(0x20, 0xb2, 0xaa));
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    img.save(&buffer, "PNG");
    return buffer.data();
}

QString sha256(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

QByteArray manifestJson(const QMap<QString, QByteArray>& files, const QString& id,
                        const QString& renderer, const QJsonObject& config,
                        const QString& version = QStringLiteral("1.0.0"),
                        const QString& minVersion = QStringLiteral("0.1.0"), int formatVersion = 1,
                        const QString& name = QStringLiteral("Sunset Shift"))
{
    QJsonObject sha;
    for (auto it = files.constBegin(); it != files.constEnd(); ++it)
        sha.insert(it.key(), sha256(it.value()));
    QJsonObject doc;
    doc.insert(QStringLiteral("format"), QStringLiteral("kaeru-screensaver"));
    doc.insert(QStringLiteral("formatVersion"), formatVersion);
    doc.insert(QStringLiteral("id"), id);
    doc.insert(QStringLiteral("name"), name);
    doc.insert(QStringLiteral("description"), QStringLiteral("Warm colours only."));
    doc.insert(QStringLiteral("version"), version);
    doc.insert(QStringLiteral("author"), QStringLiteral("Example Author"));
    doc.insert(QStringLiteral("license"), QStringLiteral("CC0-1.0"));
    doc.insert(QStringLiteral("renderer"), renderer);
    doc.insert(QStringLiteral("minKaeruVersion"), minVersion);
    doc.insert(QStringLiteral("preview"), QStringLiteral("preview.png"));
    if (!config.isEmpty())
        doc.insert(QStringLiteral("config"), config);
    if (files.contains(QStringLiteral("resources/palette.json")))
        doc.insert(QStringLiteral("resources"),
                   QJsonObject{ { QStringLiteral("palette"),
                                  QStringLiteral("resources/palette.json") } });
    doc.insert(QStringLiteral("sha256"), sha);
    return QJsonDocument(doc).toJson(QJsonDocument::Compact);
}

bool writeZipQua(const QString& path, const QMap<QString, QByteArray>& entries)
{
    QuaZip zip(path);
    if (!zip.open(QuaZip::mdCreate))
        return false;
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it) {
        QuaZipNewInfo info(it.key());
        QuaZipFile file(&zip);
        if (!file.open(QIODevice::WriteOnly, info))
            return false;
        file.write(it.value());
        file.close();
    }
    zip.close();
    return true;
}

quint32 crc32Of(const QByteArray& data)
{
    quint32 crc = 0xFFFFFFFFu;
    for (char ch : data) {
        crc ^= quint8(ch);
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ (0xEDB88320u & quint32(-int(crc & 1)));
    }
    return crc ^ 0xFFFFFFFFu;
}

struct RawEntry {
    QString name;
    QByteArray data;
    quint32 externalAttr = 0;
};

bool writeRawZip(const QString& path, const QList<RawEntry>& entries)
{
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    auto put16 = [&out](quint16 v) {
        out.putChar(char(v & 0xFF));
        out.putChar(char((v >> 8) & 0xFF));
    };
    auto put32 = [&out](quint32 v) {
        for (int i = 0; i < 4; ++i)
            out.putChar(char((v >> (8 * i)) & 0xFF));
    };
    struct Central {
        RawEntry entry;
        quint32 crc;
        qint64 offset;
    };
    QList<Central> centrals;
    for (const RawEntry& e : entries) {
        const QByteArray nameBytes = e.name.toUtf8();
        const quint32 crc = crc32Of(e.data);
        const qint64 offset = out.pos();
        put32(0x04034b50);
        put16(20);
        put16(0x800);  // UTF-8 flag
        put16(0);
        put16(0);
        put16(0);
        put32(crc);
        put32(quint32(e.data.size()));
        put32(quint32(e.data.size()));
        put16(quint16(nameBytes.size()));
        put16(0);
        out.write(nameBytes);
        out.write(e.data);
        centrals.append({ e, crc, offset });
    }
    const qint64 cdStart = out.pos();
    for (const Central& c : centrals) {
        const QByteArray nameBytes = c.entry.name.toUtf8();
        put32(0x02014b50);
        put16(0x0314);  // made by: Unix, version 20
        put16(20);
        put16(0x800);
        put16(0);
        put16(0);
        put16(0);
        put32(c.crc);
        put32(quint32(c.entry.data.size()));
        put32(quint32(c.entry.data.size()));
        put16(quint16(nameBytes.size()));
        put16(0);
        put16(0);
        put16(0);
        put16(0);
        put32(c.entry.externalAttr);
        put32(quint32(c.offset));
        out.write(nameBytes);
    }
    const qint64 cdSize = out.pos() - cdStart;
    put32(0x06054b50);
    put16(0);
    put16(0);
    put16(quint16(centrals.size()));
    put16(quint16(centrals.size()));
    put32(quint32(cdSize));
    put32(quint32(cdStart));
    put16(0);
    out.close();
    return true;
}

QMap<QString, QByteArray> goodFiles()
{
    QMap<QString, QByteArray> files;
    files.insert(QStringLiteral("preview.png"), pngBytes());
    files.insert(QStringLiteral("resources/palette.json"), QByteArray(R"({"colors":["red"]})"));
    return files;
}

bool noStagingLeft(const QString& base)
{
    for (const QString& name : QDir(base).entryList(QDir::NoDotAndDotDot))
        if (name.startsWith(QLatin1Char('.')))
            return false;
    return true;
}

} // namespace

class TestPackage final : public QObject {
    Q_OBJECT

private slots:
    void validPackageInstallsListsAndRemoves()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString base = tmp.path() + QStringLiteral("/pkgs");
        const QString zipPath = tmp.path() + QStringLiteral("/good.zip");
        const QMap<QString, QByteArray> files = goodFiles();
        QJsonObject config;
        config.insert(QStringLiteral("excludedColors"), QJsonArray{ QStringLiteral("blue") });
        QMap<QString, QByteArray> entries = files;
        entries.insert(QStringLiteral("manifest.json"),
                       manifestJson(files, QStringLiteral("org.example.sunset"),
                                    QStringLiteral("color-shift"), config));
        QVERIFY(writeZipQua(zipPath, entries));

        QString error;
        const ScreensaverPackage pkg =
            PackageImporter::validateAndInstall(zipPath, base, &error);
        QVERIFY2(!pkg.id.isEmpty(), qPrintable(error));
        QCOMPARE(pkg.renderer, QStringLiteral("color-shift"));
        QCOMPARE(pkg.config.value(QStringLiteral("excludedColors")).toStringList(),
                 QStringList{ QStringLiteral("blue") });
        QVERIFY(QFileInfo::exists(pkg.installDir + QStringLiteral("/manifest.json")));
        QVERIFY(noStagingLeft(base));

        const QList<ScreensaverPackage> installed = PackageImporter::installedPackages(base);
        QCOMPARE(installed.size(), 1);
        QCOMPARE(installed.first().name, QStringLiteral("Sunset Shift"));

        // Duplicate import rejected; original untouched.
        const QByteArray before =
            QFile(pkg.installDir + QStringLiteral("/manifest.json")).readAll();
        const ScreensaverPackage dup =
            PackageImporter::validateAndInstall(zipPath, base, &error);
        QVERIFY(dup.id.isEmpty());
        QCOMPARE(QFile(pkg.installDir + QStringLiteral("/manifest.json")).readAll(), before);

        QVERIFY(PackageImporter::removePackage(pkg.id, base, &error));
        QVERIFY(!QFileInfo::exists(pkg.installDir));
        QVERIFY(PackageImporter::installedPackages(base).isEmpty());
    }

    void rejectsTraversalAbsoluteAndDuplicates()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString base = tmp.path() + QStringLiteral("/pkgs");
        const QMap<QString, QByteArray> files = goodFiles();
        const QByteArray manifest = manifestJson(files, QStringLiteral("org.example.sunset"),
                                                 QStringLiteral("color-shift"), {});

        auto expectReject = [&](const QString& zipPath) {
            QString error;
            const ScreensaverPackage pkg =
                PackageImporter::validateAndInstall(zipPath, base, &error);
            QVERIFY2(pkg.id.isEmpty(), "package unexpectedly accepted");
            QVERIFY(noStagingLeft(base));
            QVERIFY(PackageImporter::installedPackages(base).isEmpty());
        };

        // Traversal entry.
        {
            QList<RawEntry> entries;
            entries.append({ QStringLiteral("manifest.json"), manifest, 0 });
            entries.append({ QStringLiteral("preview.png"), files.value(QStringLiteral("preview.png")), 0 });
            entries.append({ QStringLiteral("../evil.txt"), QByteArray("x"), 0 });
            const QString p = tmp.path() + QStringLiteral("/trav.zip");
            QVERIFY(writeRawZip(p, entries));
            expectReject(p);
            QVERIFY(!QFileInfo::exists(tmp.path() + QStringLiteral("/evil.txt")));
        }
        // Absolute entry.
        {
            QList<RawEntry> entries;
            entries.append({ QStringLiteral("manifest.json"), manifest, 0 });
            entries.append({ QStringLiteral("/tmp/evil.txt"), QByteArray("x"), 0 });
            const QString p = tmp.path() + QStringLiteral("/abs.zip");
            QVERIFY(writeRawZip(p, entries));
            expectReject(p);
        }
        // Duplicate entry names.
        {
            QList<RawEntry> entries;
            entries.append({ QStringLiteral("manifest.json"), manifest, 0 });
            entries.append({ QStringLiteral("preview.png"), files.value(QStringLiteral("preview.png")), 0 });
            entries.append({ QStringLiteral("preview.png"), files.value(QStringLiteral("preview.png")), 0 });
            const QString p = tmp.path() + QStringLiteral("/dup.zip");
            QVERIFY(writeRawZip(p, entries));
            expectReject(p);
        }
        // Symlink entry (Unix S_IFLNK in external attributes).
        {
            QList<RawEntry> entries;
            entries.append({ QStringLiteral("manifest.json"), manifest, 0 });
            entries.append({ QStringLiteral("preview.png"), files.value(QStringLiteral("preview.png")), 0 });
            entries.append({ QStringLiteral("resources/palette.json"), QByteArray("/etc/passwd"),
                             quint32(0xA1FF0000) });
            const QString p = tmp.path() + QStringLiteral("/link.zip");
            QVERIFY(writeRawZip(p, entries));
            expectReject(p);
        }
    }

    void rejectsBadManifestsHashesAndVersions()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString base = tmp.path() + QStringLiteral("/pkgs");
        const QMap<QString, QByteArray> files = goodFiles();

        auto tryInstall = [&](const QMap<QString, QByteArray>& entryFiles) {
            const QString p = tmp.path() + QStringLiteral("/case.zip");
            writeZipQua(p, entryFiles);
            QString error;
            return PackageImporter::validateAndInstall(p, base, &error);
        };
        auto withManifest = [&](const QByteArray& manifest) {
            QMap<QString, QByteArray> entries = files;
            entries.insert(QStringLiteral("manifest.json"), manifest);
            return entries;
        };

        // Malformed JSON.
        QVERIFY(tryInstall(withManifest(QByteArray("{not json"))).id.isEmpty());
        // Unsupported formatVersion.
        QVERIFY(tryInstall(withManifest(manifestJson(files, QStringLiteral("org.example.a"),
                                                     QStringLiteral("color-shift"), {},
                                                     QStringLiteral("1.0.0"),
                                                     QStringLiteral("0.1.0"), 2)))
                    .id.isEmpty());
        // Unknown renderer.
        QVERIFY(tryInstall(withManifest(manifestJson(files, QStringLiteral("org.example.a"),
                                                     QStringLiteral("nope"), {})))
                    .id.isEmpty());
        // Reserved built-in id.
        QVERIFY(tryInstall(withManifest(manifestJson(files, QStringLiteral("neon-horizon"),
                                                     QStringLiteral("color-shift"), {})))
                    .id.isEmpty());
        // Requires newer Kaeru.
        QVERIFY(tryInstall(withManifest(manifestJson(files, QStringLiteral("org.example.a"),
                                                     QStringLiteral("color-shift"), {},
                                                     QStringLiteral("1.0.0"),
                                                     QStringLiteral("99.0.0"))))
                    .id.isEmpty());
        // Unknown config key.
        {
            QJsonObject cfg;
            cfg.insert(QStringLiteral("explode"), true);
            QVERIFY(tryInstall(withManifest(manifestJson(files, QStringLiteral("org.example.a"),
                                                         QStringLiteral("color-shift"), cfg)))
                        .id.isEmpty());
        }
        // Bad choice value.
        {
            QJsonObject cfg;
            cfg.insert(QStringLiteral("transition"), QStringLiteral("sparkle"));
            QVERIFY(tryInstall(withManifest(manifestJson(files, QStringLiteral("org.example.a"),
                                                         QStringLiteral("color-shift"), cfg)))
                        .id.isEmpty());
        }
        // Tampered file (hash mismatch).
        {
            QMap<QString, QByteArray> entries = withManifest(manifestJson(
                files, QStringLiteral("org.example.a"), QStringLiteral("color-shift"), {}));
            entries.insert(QStringLiteral("preview.png"), pngBytes(32, 32));
            QVERIFY(tryInstall(entries).id.isEmpty());
        }
        // Oversized preview (dimension cap).
        {
            QMap<QString, QByteArray> bigFiles = files;
            bigFiles.insert(QStringLiteral("preview.png"), pngBytes(600, 600));
            QVERIFY(tryInstall(withManifest(manifestJson(bigFiles, QStringLiteral("org.example.a"),
                                                         QStringLiteral("color-shift"), {})))
                        .id.isEmpty());
        }
        QVERIFY(noStagingLeft(base));
        QVERIFY(PackageImporter::installedPackages(base).isEmpty());
    }

    void oversizedEntryRejectedAndRemovalGuards()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString base = tmp.path() + QStringLiteral("/pkgs");
        QMap<QString, QByteArray> files = goodFiles();
        files.insert(QStringLiteral("resources/big.json"), QByteArray(3 * 1024 * 1024, 'x'));
        QMap<QString, QByteArray> entries = files;
        entries.insert(QStringLiteral("manifest.json"),
                       manifestJson(files, QStringLiteral("org.example.big"),
                                    QStringLiteral("color-shift"), {}));
        const QString p = tmp.path() + QStringLiteral("/big.zip");
        QVERIFY(writeZipQua(p, entries));
        QString error;
        QVERIFY(PackageImporter::validateAndInstall(p, base, &error).id.isEmpty());

        // Removal guards.
        QVERIFY(!PackageImporter::removePackage(QStringLiteral("neon-horizon"), base, &error));
        QVERIFY(!PackageImporter::removePackage(QStringLiteral("../outside"), base, &error));
        QVERIFY(!PackageImporter::removePackage(QStringLiteral("org.example.missing"), base, &error));
    }
};

QTEST_MAIN(TestPackage)
#include "test_package.moc"
