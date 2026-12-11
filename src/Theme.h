#pragma once

#include <QColor>

namespace Theme {

enum Mode { System = 0, Light = 1, Dark = 2 };

void apply(Mode mode); // sets the application palette and stylesheet
Mode mode();
bool isDark();
QColor accent();
QColor muted();

} // namespace Theme
