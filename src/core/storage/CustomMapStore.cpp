#include "core/storage/CustomMapStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <algorithm>

namespace nonetgrid {

CustomMapStore::CustomMapStore(QString directory)
    : m_directory(directory.trimmed())
{
    if (m_directory.isEmpty())
        m_directory = defaultDirectory();
}

QString CustomMapStore::defaultDirectory()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    if (appDir.isEmpty())
        return QDir::current().filePath(QStringLiteral("exmaps"));
    return QDir(appDir).filePath(QStringLiteral("exmaps"));
}

QString CustomMapStore::directory() const
{
    return m_directory;
}

bool CustomMapStore::ensureDirectory(QString *error) const
{
    QDir dir(m_directory);
    if (dir.exists())
        return true;
    if (QDir().mkpath(m_directory))
        return true;
    if (error)
        *error = QStringLiteral("无法创建关卡文件夹：%1").arg(m_directory);
    return false;
}

QString CustomMapStore::pathFor(const QString &id) const
{
    if (id.isEmpty())
        return QString();
    return QDir(m_directory).filePath(id + QStringLiteral(".ngmap"));
}

bool CustomMapStore::contains(const QString &id) const
{
    const QString path = pathFor(id);
    return !path.isEmpty() && QFileInfo::exists(path);
}

QList<MapDocument> CustomMapStore::documents() const
{
    QList<MapDocument> result;
    QDir dir(m_directory);
    if (!dir.exists())
        return result;

    const QStringList files = dir.entryList({QStringLiteral("*.ngmap")}, QDir::Files, QDir::Name);
    result.reserve(files.size());
    for (const QString &name : files) {
        QString error;
        const MapDocument doc = MapDocument::load(dir.filePath(name), &error);
        if (doc.valid)
            result.append(doc);
    }

    std::sort(result.begin(), result.end(), [](const MapDocument &a, const MapDocument &b) {
        if (a.difficulty != b.difficulty)
            return static_cast<int>(a.difficulty) < static_cast<int>(b.difficulty);
        return QString::localeAwareCompare(a.title, b.title) < 0;
    });
    return result;
}

MapDocument CustomMapStore::importFile(const QString &sourcePath, QString *error) const
{
    MapDocument doc = MapDocument::load(sourcePath, error);
    if (!doc.valid)
        return doc;

    QString directoryError;
    if (!ensureDirectory(&directoryError)) {
        if (error)
            *error = directoryError;
        return MapDocument();
    }

    QString saveError;
    const QString target = pathFor(doc.stableId());
    if (!doc.save(target, &saveError)) {
        if (error)
            *error = saveError;
        return MapDocument();
    }

    if (error)
        error->clear();
    return doc;
}

bool CustomMapStore::saveDocument(const MapDocument &document, QString *savedPath,
                                  QString *error) const
{
    if (!document.valid || document.stableId().isEmpty()) {
        if (error)
            *error = QStringLiteral("关卡内容不合法，无法保存");
        return false;
    }

    QString directoryError;
    if (!ensureDirectory(&directoryError)) {
        if (error)
            *error = directoryError;
        return false;
    }

    const QString target = pathFor(document.stableId());
    if (!document.save(target, error))
        return false;

    if (savedPath)
        *savedPath = target;
    return true;
}

}  // namespace nonetgrid
