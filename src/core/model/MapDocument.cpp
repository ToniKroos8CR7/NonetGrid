#include "core/model/MapDocument.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>

namespace nonetgrid {
namespace {

constexpr int kMinSize = 2;
constexpr int kMaxSize = 40;
constexpr int kMaxTitleLength = 24;
constexpr int kIdPrefixLength = 12;

QString defaultTitle()
{
    return QStringLiteral("自定义关卡");
}

/// Accepts '#'/'1'/'X' as filled and '.'/'0'/' ' as empty; anything else fails.
QString normalizeRow(const QString &raw, bool *ok)
{
    QString out;
    out.reserve(raw.size());
    for (const QChar ch : raw) {
        if (ch == QLatin1Char('#') || ch == QLatin1Char('1') || ch == QLatin1Char('X')
            || ch == QLatin1Char('x')) {
            out.append(QLatin1Char('#'));
        } else if (ch == QLatin1Char('.') || ch == QLatin1Char('0') || ch == QLatin1Char(' ')) {
            out.append(QLatin1Char('.'));
        } else {
            *ok = false;
            return QString();
        }
    }
    *ok = true;
    return out;
}

bool difficultyFromValue(const QJsonValue &value, Difficulty *out)
{
    if (value.isDouble()) {
        const int index = value.toInt(-1);
        if (index >= 0 && index < Puzzle::allDifficulties().size()) {
            *out = static_cast<Difficulty>(index);
            return true;
        }
        return false;
    }
    if (!value.isString())
        return false;

    const QString text = value.toString().trimmed();
    if (text.isEmpty())
        return false;

    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        if (text.compare(info.key, Qt::CaseInsensitive) == 0
            || text.compare(info.name, Qt::CaseInsensitive) == 0
            || text.compare(info.chapterRoman, Qt::CaseInsensitive) == 0) {
            *out = info.level;
            return true;
        }
    }
    return false;
}

}  // namespace

QString MapDocument::formatTag()
{
    return QStringLiteral("nonetgrid-map");
}

QString MapDocument::fileFilter()
{
    return QStringLiteral("NonetGrid 关卡 (*.ngmap);;所有文件 (*.*)");
}

QString MapDocument::ensureExtension(const QString &filePath)
{
    if (filePath.isEmpty() || filePath.endsWith(QStringLiteral(".ngmap"), Qt::CaseInsensitive))
        return filePath;
    return filePath + QStringLiteral(".ngmap");
}

Difficulty MapDocument::difficultyForSize(int size)
{
    if (size <= 8)
        return Difficulty::Easy;
    if (size <= 10)
        return Difficulty::Medium;
    if (size <= 15)
        return Difficulty::Hard;
    return Difficulty::Master;
}

QString MapDocument::idFor(int size, const QStringList &rows)
{
    QByteArray payload = QByteArray::number(size);
    payload.append('|');
    payload.append(rows.join(QLatin1Char('\n')).toUtf8());
    const QByteArray digest = QCryptographicHash::hash(payload, QCryptographicHash::Sha1).toHex();
    return QStringLiteral("ex-") + QString::fromLatin1(digest.left(kIdPrefixLength));
}

bool MapDocument::isExternalId(const QString &id)
{
    return id.startsWith(QStringLiteral("ex-"));
}

int MapDocument::filledCount() const
{
    int count = 0;
    for (const QString &row : rows) {
        for (const QChar ch : row) {
            if (ch == QLatin1Char('#'))
                ++count;
        }
    }
    return count;
}

QString MapDocument::stableId() const
{
    if (size <= 0 || rows.size() != size)
        return QString();
    return idFor(size, rows);
}

MapDocument MapDocument::fromPuzzle(const Puzzle &puzzle, const QString &fallbackTitle)
{
    MapDocument doc;
    doc.size = puzzle.size;
    doc.rows = puzzle.rows;
    doc.difficulty = puzzle.difficulty;
    doc.title = puzzle.title.trimmed();
    if (doc.title.isEmpty())
        doc.title = fallbackTitle.trimmed();
    if (doc.title.isEmpty())
        doc.title = defaultTitle();
    doc.title = doc.title.left(kMaxTitleLength);
    doc.valid = doc.size >= kMinSize && doc.size <= kMaxSize
                && doc.rows.size() == doc.size && doc.filledCount() > 0;
    if (!doc.valid)
        doc.error = QStringLiteral("图案为空或尺寸不合法");
    return doc;
}

MapDocument MapDocument::decode(const QByteArray &bytes, QString *error)
{
    auto fail = [error](const MapDocument &doc, const QString &reason) {
        MapDocument copy = doc;
        copy.valid = false;
        copy.error = reason;
        if (error)
            *error = reason;
        return copy;
    };

    MapDocument doc;

    QJsonParseError parseError;
    const QJsonDocument json = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(doc, QStringLiteral("不是有效的 .ngmap 文件（JSON 解析失败）"));
    if (!json.isObject())
        return fail(doc, QStringLiteral("不是有效的 .ngmap 文件（根节点必须是对象）"));

    const QJsonObject root = json.object();
    const QJsonValue formatValue = root.value(QStringLiteral("format"));
    if (formatValue.isString() && formatValue.toString() != formatTag())
        return fail(doc, QStringLiteral("文件格式标记不是 nonetgrid-map"));

    int size = root.value(QStringLiteral("size")).toInt(0);
    if (size <= 0) {
        const QJsonValue rowsValue = root.value(QStringLiteral("rows"));
        if (rowsValue.isArray())
            size = rowsValue.toArray().size();
    }
    if (size < kMinSize || size > kMaxSize) {
        return fail(doc, QStringLiteral("地图尺寸需在 %1 到 %2 之间").arg(kMinSize).arg(kMaxSize));
    }

    const QJsonValue rowsValue = root.value(QStringLiteral("rows"));
    if (!rowsValue.isArray())
        return fail(doc, QStringLiteral("缺少 rows 数组"));
    const QJsonArray rowsArray = rowsValue.toArray();
    if (rowsArray.size() != size)
        return fail(doc, QStringLiteral("rows 行数与尺寸 %1 不一致").arg(size));

    QStringList rows;
    rows.reserve(size);
    for (int row = 0; row < size; ++row) {
        if (!rowsArray.at(row).isString()) {
            return fail(doc, QStringLiteral("第 %1 行不是字符串").arg(row + 1));
        }
        bool ok = false;
        const QString normalized = normalizeRow(rowsArray.at(row).toString(), &ok);
        if (!ok) {
            return fail(doc, QStringLiteral("第 %1 行含有无法识别的字符（只支持 # . X 1 0）")
                               .arg(row + 1));
        }
        if (normalized.size() != size) {
            return fail(doc, QStringLiteral("第 %1 行长度为 %2，应为 %3")
                               .arg(row + 1)
                               .arg(normalized.size())
                               .arg(size));
        }
        rows.append(normalized);
    }

    int filled = 0;
    for (const QString &row : rows)
        filled += static_cast<int>(row.count(QLatin1Char('#')));
    if (filled <= 0)
        return fail(doc, QStringLiteral("图案里至少需要一个方块"));

    doc.size = size;
    doc.rows = rows;

    Difficulty difficulty = difficultyForSize(size);
    difficultyFromValue(root.value(QStringLiteral("difficulty")), &difficulty);
    doc.difficulty = difficulty;

    QString title = root.value(QStringLiteral("title")).toString().trimmed();
    if (title.isEmpty())
        title = QStringLiteral("%1 × %2 关卡").arg(size).arg(size);
    doc.title = title.left(kMaxTitleLength);
    doc.valid = true;
    doc.error.clear();
    if (error)
        error->clear();
    return doc;
}

MapDocument MapDocument::load(const QString &filePath, QString *error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        MapDocument doc;
        const QString reason = QStringLiteral("无法读取文件：%1").arg(filePath);
        doc.error = reason;
        if (error)
            *error = reason;
        return doc;
    }
    return decode(file.readAll(), error);
}

QByteArray MapDocument::encode() const
{
    QJsonObject root;
    root.insert(QStringLiteral("format"), formatTag());
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("title"), title);
    root.insert(QStringLiteral("difficulty"), Puzzle::infoFor(difficulty).key);
    root.insert(QStringLiteral("size"), size);

    QJsonArray rowsArray;
    for (const QString &row : rows)
        rowsArray.append(row);
    root.insert(QStringLiteral("rows"), rowsArray);

    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool MapDocument::save(const QString &filePath, QString *error) const
{
    const QString target = ensureExtension(filePath);
    if (target.isEmpty()) {
        if (error)
            *error = QStringLiteral("保存路径为空");
        return false;
    }

    const QFileInfo info(target);
    if (!info.dir().exists() && !QDir().mkpath(info.dir().absolutePath())) {
        if (error)
            *error = QStringLiteral("无法创建目录：%1").arg(info.dir().absolutePath());
        return false;
    }

    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("无法写入文件：%1").arg(target);
        return false;
    }
    file.write(encode());
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("写入文件失败：%1").arg(target);
        return false;
    }
    if (error)
        error->clear();
    return true;
}

Puzzle MapDocument::toPuzzle() const
{
    Puzzle puzzle;
    puzzle.id = stableId();
    puzzle.title = title.isEmpty() ? defaultTitle() : title;
    puzzle.difficulty = difficulty;
    puzzle.size = size;
    puzzle.rows = rows;
    puzzle.valid = valid && size > 0 && rows.size() == size;
    return puzzle;
}

}  // namespace nonetgrid
