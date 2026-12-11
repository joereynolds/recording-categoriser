#include "Theme.h"

#include <QApplication>
#include <QPalette>
#include <QStyleHints>

namespace Theme {

namespace {
Mode s_mode = System;
bool s_dark = false;

QString rgba(const QColor &c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

struct Colors {
    QColor window, base, alt, button, text, mid, midlight, light, dark, placeholder, disabled, tooltip;
    QColor sidebar, chrome, divider;
};

Colors colors(bool dark)
{
    if (dark)
        return {{30, 31, 34},  {35, 36, 40},  {40, 41, 45},  {46, 48, 53},  {226, 228, 232},
                {60, 62, 68},  {52, 54, 59},  {68, 70, 77},  {18, 19, 21},  {118, 122, 130},
                {104, 107, 115}, {50, 52, 57}, {26, 27, 30},  {24, 25, 28},  {47, 49, 54}};
    return {{244, 245, 247}, {255, 255, 255}, {248, 249, 250}, {252, 252, 253}, {30, 33, 38},
            {210, 213, 218}, {228, 230, 234}, {255, 255, 255}, {170, 174, 180}, {142, 147, 154},
            {160, 164, 170}, {255, 255, 255}, {238, 240, 243}, {250, 251, 252}, {222, 225, 229}};
}

QPalette makePalette(bool dark)
{
    const Colors c = colors(dark);
    const QColor acc = dark ? QColor(98, 146, 246) : QColor(52, 108, 224);
    QPalette p;
    p.setColor(QPalette::Window, c.window);
    p.setColor(QPalette::WindowText, c.text);
    p.setColor(QPalette::Base, c.base);
    p.setColor(QPalette::AlternateBase, c.alt);
    p.setColor(QPalette::Button, c.button);
    p.setColor(QPalette::ButtonText, c.text);
    p.setColor(QPalette::Text, c.text);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Mid, c.mid);
    p.setColor(QPalette::Midlight, c.midlight);
    p.setColor(QPalette::Light, c.light);
    p.setColor(QPalette::Dark, c.dark);
    p.setColor(QPalette::Shadow, Qt::black);
    p.setColor(QPalette::PlaceholderText, c.placeholder);
    p.setColor(QPalette::ToolTipBase, c.tooltip);
    p.setColor(QPalette::ToolTipText, c.text);
    p.setColor(QPalette::Highlight, acc);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, acc);
    p.setColor(QPalette::LinkVisited, acc.darker(120));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, acc);
#endif
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, c.disabled);
    p.setColor(QPalette::Disabled, QPalette::Highlight, c.mid);
    return p;
}

QString styleSheet(bool dark)
{
    const Colors c = colors(dark);
    const QColor acc = dark ? QColor(98, 146, 246) : QColor(52, 108, 224);
    QColor hover = dark ? QColor(255, 255, 255, 16) : QColor(0, 0, 0, 13);
    QColor selected = acc;
    selected.setAlpha(dark ? 70 : 45);
    const QColor mutedC = dark ? QColor(139, 143, 152) : QColor(104, 110, 120);

    QString s = QStringLiteral(R"(
QToolBar { background: @CHROME@; border: none; border-bottom: 1px solid @DIVIDER@; padding: 6px 10px; spacing: 4px; }
QToolBar QToolButton { padding: 5px 9px; border-radius: 6px; border: none; }
QToolBar QToolButton:hover { background: @HOVER@; }
QToolBar QToolButton:pressed, QToolBar QToolButton:checked { background: @SELECTED@; }
QToolBar QToolButton::menu-indicator { image: none; width: 0px; }
QLineEdit#search { background: palette(base); border: 1px solid @DIVIDER@; border-radius: 15px; padding: 5px 10px; min-height: 19px; }
QLineEdit#search:focus { border: 1px solid palette(highlight); }

QWidget#sidebar { background: @SIDEBAR@; }
QScrollArea#sidebarScroll, QScrollArea#sidebarScroll > QWidget > QWidget#sidebar { background: @SIDEBAR@; border: none; }
QScrollArea#sidebarScroll QScrollBar:vertical { background: transparent; width: 8px; margin: 2px 1px 2px 0px; border: none; }
QScrollArea#sidebarScroll QScrollBar::handle:vertical { background: @DIVIDER@; border-radius: 3px; min-height: 30px; }
QScrollArea#sidebarScroll QScrollBar::handle:vertical:hover { background: @MUTED@; }
QScrollArea#sidebarScroll QScrollBar::add-line:vertical, QScrollArea#sidebarScroll QScrollBar::sub-line:vertical { height: 0px; border: none; background: none; }
QScrollArea#sidebarScroll QScrollBar::add-page:vertical, QScrollArea#sidebarScroll QScrollBar::sub-page:vertical { background: none; }
QWidget#sidebar QListWidget { background: transparent; border: none; outline: 0; }
QWidget#sidebar QListWidget::item { padding: 4px 6px; margin: 0px 8px; border-radius: 6px; color: palette(text); }
QWidget#sidebar QListWidget::item:hover { background: @HOVER@; }
QWidget#sidebar QListWidget::item:selected { background: @SELECTED@; color: palette(text); }
QWidget#sidebar QListWidget::indicator { width: 13px; height: 13px; border-radius: 4px; border: 1px solid palette(mid); background: palette(base); }
QWidget#sidebar QListWidget::indicator:hover { border: 1px solid palette(highlight); }
QWidget#sidebar QListWidget::indicator:checked { background: palette(highlight); border: 1px solid palette(highlight); image: url(:/resources/check.svg); }
QLabel#sectionLabel { color: @MUTED@; padding: 14px 0px 4px 16px; font-weight: 600; }
QPushButton#linkButton { color: @MUTED@; border: none; background: transparent; padding: 14px 16px 4px 0px; }
QPushButton#linkButton:hover { color: palette(highlight); }

QTableView { background: palette(base); border: none; }
QHeaderView { background: palette(base); }
QHeaderView::section { background: palette(base); color: @MUTED@; border: none; border-bottom: 1px solid @DIVIDER@; padding: 7px 8px; font-weight: 600; }
QHeaderView::section:hover { color: palette(text); }
QTableCornerButton::section { background: palette(base); border: none; }
QSplitter::handle { background: @DIVIDER@; }
QSplitter::handle:horizontal { width: 1px; }

QWidget#detailPanel { background: palette(window); }
QWidget#detailPanel QLabel { color: @MUTED@; }
QWidget#detailPanel QLabel#fileInfo { color: @MUTED@; }
QLineEdit#fileNameEdit { border: 1px solid transparent; background: transparent; padding: 2px 3px; font-weight: 600; color: @MUTED@; }
QLineEdit#fileNameEdit:hover { border: 1px solid @DIVIDER@; }
QLineEdit#fileNameEdit:focus { border: 1px solid palette(highlight); background: palette(base); color: palette(text); }
QLabel#renameError { color: #d06a6a; }
QPushButton#inlineLink { border: none; background: transparent; color: palette(highlight); padding: 2px 4px; }
QPushButton#inlineLink:hover { text-decoration: underline; }
QLineEdit#titleEdit { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 4px 6px; }
QLineEdit#titleEdit:hover { border: 1px solid @DIVIDER@; }
QLineEdit#titleEdit:focus { border: 1px solid palette(highlight); background: palette(base); }
QWidget#detailPanel QPlainTextEdit { background: palette(base); border: 1px solid @DIVIDER@; border-radius: 8px; padding: 4px; }
QWidget#detailPanel QPlainTextEdit:focus { border: 1px solid palette(highlight); }
QLineEdit#tagInput { background: palette(base); border: 1px solid @DIVIDER@; border-radius: 6px; padding: 4px 8px; }
QLineEdit#tagInput:focus { border: 1px solid palette(highlight); }
QPushButton#pill { background: palette(button); border: 1px solid @DIVIDER@; border-radius: 6px; padding: 5px 12px; }
QPushButton#pill:hover { background: @HOVER@; }

QFrame#noticeBar { background: @SELECTED@; border: none; border-bottom: 1px solid @DIVIDER@; }
QFrame#noticeBar[danger="true"] { background: rgba(214,96,96,0.22); }
QPushButton#noticeAction { background: palette(base); border: 1px solid @DIVIDER@; border-radius: 6px; padding: 4px 12px; font-weight: 600; }
QPushButton#noticeAction:hover { border: 1px solid palette(highlight); }
QLineEdit#noticeInput { background: palette(base); border: 1px solid palette(highlight); border-radius: 6px; padding: 3px 8px; }
QToolButton#noticeClose { border: none; background: transparent; font-size: 16px; padding: 0px 6px; color: @MUTED@; }
QToolButton#noticeClose:hover { color: palette(text); }

QWidget#playerBar { background: @CHROME@; border-top: 1px solid @DIVIDER@; }
QToolButton#playButton { background: palette(highlight); border: none; border-radius: 19px; min-width: 38px; max-width: 38px; min-height: 38px; max-height: 38px; }
QToolButton#playButton:hover { background: @ACCENT_HOVER@; }
QToolButton#transport { border: none; border-radius: 6px; padding: 4px; }
QToolButton#transport:hover { background: @HOVER@; }
QLabel#nowTitle { font-weight: 600; }
QLabel#muted { color: @MUTED@; }
QStatusBar { background: @CHROME@; color: @MUTED@; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @MUTED@; }

QPushButton#primaryButton { background: palette(highlight); color: white; border: none; border-radius: 8px; padding: 10px 20px; font-weight: 600; }
QPushButton#primaryButton:hover { background: @ACCENT_HOVER@; }
QLabel#welcomeTitle { color: palette(text); }

QToolTip { background: @TOOLTIP@; color: palette(text); border: 1px solid @DIVIDER@; padding: 4px 6px; border-radius: 4px; }
QMenu { background: palette(base); border: 1px solid @DIVIDER@; padding: 4px; }
QMenu::item { padding: 5px 24px 5px 10px; border-radius: 4px; }
QMenu::item:selected { background: palette(highlight); color: white; }
QMenu::separator { height: 1px; background: @DIVIDER@; margin: 4px 6px; }
QMenu::icon { padding-left: 6px; }
)");
    s.replace(QLatin1String("@CHROME@"), c.chrome.name())
        .replace(QLatin1String("@SIDEBAR@"), c.sidebar.name())
        .replace(QLatin1String("@DIVIDER@"), c.divider.name())
        .replace(QLatin1String("@TOOLTIP@"), c.tooltip.name())
        .replace(QLatin1String("@HOVER@"), rgba(hover))
        .replace(QLatin1String("@SELECTED@"), rgba(selected))
        .replace(QLatin1String("@MUTED@"), mutedC.name())
        .replace(QLatin1String("@ACCENT_HOVER@"), (dark ? acc.lighter(112) : acc.darker(110)).name());
    return s;
}
} // namespace

Mode mode() { return s_mode; }
bool isDark() { return s_dark; }
QColor accent() { return s_dark ? QColor(98, 146, 246) : QColor(52, 108, 224); }
QColor muted() { return s_dark ? QColor(139, 143, 152) : QColor(104, 110, 120); }

void apply(Mode m)
{
    s_mode = m;
    bool dark = m == Dark;
    if (m == System)
        dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    s_dark = dark;
    qApp->setPalette(makePalette(dark));
    qApp->setStyleSheet(styleSheet(dark));
}

} // namespace Theme
