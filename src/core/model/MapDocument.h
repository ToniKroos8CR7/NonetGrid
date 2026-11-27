#pragma once

#include "core/model/Puzzle.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace nonetgrid {

/**
 * Portable description of one user authored or externally imported Nonogram.
 *
 * The on-disk form (`.ngmap`) is indented UTF-8 JSON so a map can be shared,
 * reviewed and hand edited:
 *
 * ```json
 * {
 *     "format": "nonetgrid-map",
 *     "version": 1,
 *     "title": "星夜小屋",
 *     "difficulty": "medium",
 *     "size": 10,
 *     "rows": ["..........", "..####...."]
 * }
 * ```
 *
 * Decoding is deliberately tolerant about cosmetic details (difficulty may be
 * spelled by key, by Chinese name or by chapter numeral; `X`/`1` are accepted
 * as filled cells) but strict about geometry: every row must be exactly
 * `size` cells wide and the pattern must contain at least one filled cell.
 */
struct MapDocument
{
    QString title;
    Difficulty difficulty = Difficulty::Medium;
    int size = 0;
    QStringList rows;
    bool valid = false;
    QString error;

    /// Snapshot an existing puzzle into a document (export/share path).
    static MapDocument fromPuzzle(const Puzzle &puzzle,
                                  const QString &fallbackTitle = QString());

    /// Parse raw file bytes; `error` receives a user facing reason on failure.
    static MapDocument decode(const QByteArray &bytes, QString *error = nullptr);
    static MapDocument load(const QString &filePath, QString *error = nullptr);

    QByteArray encode() const;
    bool save(const QString &filePath, QString *error = nullptr) const;

    /// Playable puzzle view: id is content derived, so replaying the same map
    /// keeps its progress record.
    Puzzle toPuzzle() const;

    int filledCount() const;
    QString stableId() const;

    static QString idFor(int size, const QStringList &rows);
    static bool isExternalId(const QString &id);
    static QString ensureExtension(const QString &filePath);
    static Difficulty difficultyForSize(int size);
    static QString formatTag();
    static QString fileFilter();
};

}  // namespace nonetgrid
