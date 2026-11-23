#pragma once

#include <QColor>
#include <QCursor>

namespace nonetgrid {
namespace MonumentCursor {

// Crisp architectural geometric custom cursors rendered with HiDPI antialiasing
QCursor arrow();
QCursor pointer();
QCursor boardFill(const QColor &accentColor);
QCursor boardCross(const QColor &accentColor);

}  // namespace MonumentCursor
}  // namespace nonetgrid
