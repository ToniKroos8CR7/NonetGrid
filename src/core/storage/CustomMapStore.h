#pragma once

#include "core/model/MapDocument.h"

#include <QList>
#include <QString>

namespace nonetgrid {

/**
 * The user's external map shelf: every imported or hand authored `.ngmap`
 * lives in one flat directory (`exmaps/` next to the executable by default),
 * which keeps sharing simple — drop a file in, it shows up in the list.
 */
class CustomMapStore
{
public:
    explicit CustomMapStore(QString directory = QString());

    QString directory() const;
    static QString defaultDirectory();

    bool ensureDirectory(QString *error = nullptr) const;

    /// Every parseable map in the shelf, ordered by difficulty then title.
    QList<MapDocument> documents() const;

    /// Copy/validate an external file into the shelf; invalid files are rejected
    /// with a user facing reason and nothing is written.
    MapDocument importFile(const QString &sourcePath, QString *error = nullptr) const;

    /// Write a document into the shelf under its content derived id.
    bool saveDocument(const MapDocument &document, QString *savedPath = nullptr,
                      QString *error = nullptr) const;

    QString pathFor(const QString &id) const;
    bool contains(const QString &id) const;

private:
    QString m_directory;
};

}  // namespace nonetgrid
