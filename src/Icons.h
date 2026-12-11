#pragma once

#include <QColor>
#include <QIcon>

// Small line icons drawn in code so they can be tinted to match the theme.
namespace Icons {

enum Name { Play, Pause, Stop, Back, Forward, Folder, Refresh, Help, Contrast, Volume, Search, Music, Trash, Pencil, Archive };

QIcon icon(Name name, const QColor &color);

} // namespace Icons
