#include "Theme.h"

#include <QApplication>
#include <QLabel>
#include <QPalette>

namespace theme {

const Colors& colors()
{
    static const Colors c;
    return c;
}

QFont uiFont(double px, bool bold)
{
    QFont f("Segoe UI");
    f.setPixelSize(static_cast<int>(px + 0.5));
    f.setBold(bold);
    return f;
}

QFont monoFont(double px, bool bold)
{
    QFont f("Consolas");
    f.setStyleHint(QFont::Monospace);
    f.setPixelSize(static_cast<int>(px + 0.5));
    f.setBold(bold);
    return f;
}

QLabel* caption(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text.toUpper(), parent);
    l->setProperty("role", "caption");
    QFont f = uiFont(10.5, true);
    f.setLetterSpacing(QFont::PercentageSpacing, 106);
    l->setFont(f);
    return l;
}

static QString css(const QColor& c) { return c.name(QColor::HexRgb); }

void apply(QApplication& app)
{
    const Colors& c = colors();
    app.setStyle("Fusion");
    app.setFont(uiFont(12));

    QPalette p;
    p.setColor(QPalette::Window, c.panel);
    p.setColor(QPalette::WindowText, c.text);
    p.setColor(QPalette::Base, c.bg);
    p.setColor(QPalette::AlternateBase, c.panel);
    p.setColor(QPalette::Text, c.text);
    p.setColor(QPalette::Button, c.bg);
    p.setColor(QPalette::ButtonText, c.text);
    p.setColor(QPalette::Highlight, c.accent);
    p.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    p.setColor(QPalette::ToolTipBase, c.bg);
    p.setColor(QPalette::ToolTipText, c.text);
    p.setColor(QPalette::PlaceholderText, c.faint);
    p.setColor(QPalette::Link, c.accent);
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x9a, 0x9a, 0x9a));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x9a, 0x9a, 0x9a));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x9a, 0x9a, 0x9a));
    app.setPalette(p);

    QString s = R"(
QMainWindow, QDialog { background: @bg; }
QToolTip { background: @bg; color: @text; border: 1px solid @faint; padding: 4px 6px; }

/* menus */
QMenuBar { background: @panel; border-bottom: 1px solid @line; padding: 2px 4px; }
QMenuBar::item { padding: 4px 9px; border-radius: 4px; background: transparent; }
QMenuBar::item:selected, QMenuBar::item:pressed { background: rgba(0,0,0,18); }
QMenu { background: #ffffff; border: 1px solid #d4d4d4; padding: 4px; }
QMenu::item { padding: 6px 28px 6px 26px; border-radius: 4px; }
QMenu::item:selected { background: #f0f0f0; color: @text; }
QMenu::item:disabled { color: #9a9a9a; }
QMenu::separator { height: 1px; background: #e5e5e5; margin: 4px 6px; }
QMenu::indicator { width: 13px; height: 13px; left: 7px; }

/* bars and panel headers */
QWidget#docBar, QWidget#modeBar, QWidget#panelHeader, QWidget#subBar, QWidget#infoTabBar { background: @panel; }
QWidget#docBar { border-bottom: 1px solid @line; }
QWidget#modeBar, QWidget#infoTabBar { border-bottom: 1px solid @line; }
QWidget#infoTabBar { border-top: 1px solid @line; }
QWidget#subBar { background: @bg; border-bottom: 1px solid @line; }
QWidget#panelHeader { border-bottom: 1px solid @line; }
QWidget#infoStrip { background: @bg; border-bottom: 1px solid @line; }
QWidget#field { border-right: 1px solid @line; }
QWidget#controls { background: @panel; }
QWidget#controlSection { border-bottom: 1px solid @line; }
QLabel[role="caption"] { color: @faint; }
QLabel[role="faint"] { color: @faint; }
QLabel[role="title"] { font-weight: 600; }

/* document tabs (open charts) */
QTabBar#docTabs { background: @panel; }
QTabBar#docTabs::tab { height: 27px; padding: 0 4px 0 10px; border: none; border-right: 1px solid @line;
                       background: @panel; color: @dim; }
QTabBar#docTabs::tab:selected { background: @bg; color: @text; border-top: 2px solid @accent; }
QTabBar#docTabs::tab:hover:!selected { background: @panel2; }
QTabBar#docTabs::close-button { subcontrol-position: right; margin: 0 2px; }

/* mode tabs (Natal / Dasha / Transits ...) */
QTabBar#modeTabs::tab { height: 29px; padding: 0 14px; border: none; border-right: 1px solid @line;
                        background: @panel; color: @dim; }
QTabBar#modeTabs::tab:selected { background: @bg; color: @text; font-weight: 600; border-top: 2px solid @accent; }
QTabBar#modeTabs::tab:hover:!selected:enabled { background: @panel2; }
QTabBar#modeTabs::tab:disabled { color: #a8a8a8; }

/* sub tabs (D1 / D9 ...) */
QTabBar#subTabs::tab { height: 22px; padding: 0 10px; margin: 3px 1px; border: 1px solid transparent;
                       background: @bg; color: @dim; }
QTabBar#subTabs::tab:selected { border-color: @line; color: @accent; font-weight: 600; }
QTabBar#subTabs::tab:hover:!selected { background: @panel2; }

/* info panel tabs */
QTabBar#infoTabs::tab { height: 25px; padding: 0 10px; border: none; background: @panel; color: @dim; }
QTabBar#infoTabs::tab:selected { background: @bg; color: @text; border-bottom: 2px solid @accent; }
QTabBar#infoTabs::tab:hover:!selected { background: @panel2; }

/* inputs */
QLineEdit, QComboBox, QAbstractSpinBox, QPlainTextEdit { background: @bg; border: 1px solid @line;
        border-radius: 0; padding: 0 5px; min-height: 22px; selection-background-color: @accent; }
QPlainTextEdit { padding: 4px; }
QLineEdit:focus, QComboBox:focus, QAbstractSpinBox:focus, QPlainTextEdit:focus { border-color: @accent; }
QComboBox::drop-down { border: none; width: 16px; }
QComboBox QAbstractItemView { border: 1px solid #d4d4d4; selection-background-color: @accentBg; selection-color: @text; }

QPushButton, QToolButton#tb { background: @bg; border: 1px solid @line; border-radius: 0; padding: 0 10px; min-height: 22px; }
QPushButton:hover, QToolButton#tb:hover { border-color: @faint; }
QPushButton:pressed, QToolButton#tb:pressed { background: @panel2; }
QPushButton:disabled { color: #9a9a9a; }
QPushButton[primary="true"] { background: @text; color: #ffffff; border-color: @text; }
QPushButton[primary="true"]:hover { background: #333333; }
QPushButton:default { border-color: @faint; }

QToolButton#iconButton { border: none; background: transparent; padding: 2px; }
QToolButton#iconButton:hover { background: @panel2; }

/* segmented switches */
QWidget#seg { border: 1px solid @line; background: @bg; }
QWidget#seg QToolButton { border: none; border-right: 1px solid @line; background: @bg; padding: 0 9px; min-height: 20px; color: @text; }
QWidget#seg QToolButton:last-child { border-right: none; }
QWidget#seg QToolButton:checked { background: @accentBg; color: @accent; }
QWidget#seg QToolButton:hover:!checked { background: @panel2; }

QCheckBox { spacing: 6px; }

/* tables */
QTableView, QTreeView, QListView { background: @bg; border: none; gridline-color: @panel2;
        selection-background-color: @accentBg; selection-color: @text; outline: 0; }
QTableView::item, QTreeView::item { padding: 0 4px; }
QTreeView::item { height: 20px; }
QHeaderView { background: @panel; }
QHeaderView::section { background: @panel; color: @faint; border: none; border-bottom: 1px solid @line;
        padding: 0 6px; height: 20px; font-size: 10.5px; font-weight: 600; }
QListView#chartList { background: @panel; }
QListView#chartList::item { padding: 5px 10px; border-bottom: 1px solid @panel2; }
QListView#chartList::item:selected { background: @accentBg; color: @text; }

QSplitter::handle { background: @line; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }
QScrollArea { border: none; }

QStatusBar { background: @panel; border-top: 1px solid @line; color: @faint; font-size: 11px; min-height: 22px; }
QStatusBar::item { border: none; }
QStatusBar QLabel { padding: 0 6px; }
)";
    s.replace("@accentBg", css(c.accentBg));
    s.replace("@panel2", css(c.panel2));
    s.replace("@panel", css(c.panel));
    s.replace("@bg", css(c.bg));
    s.replace("@line", css(c.line));
    s.replace("@text", css(c.text));
    s.replace("@dim", css(c.dim));
    s.replace("@faint", css(c.faint));
    s.replace("@accent", css(c.accent));
    app.setStyleSheet(s);
}

} // namespace theme
