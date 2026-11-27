#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;
class QLabel;
class QWidget;

// One place for the workbench look: colours, fonts and the application stylesheet.
// Everything else should take colours from here, so a dark theme only has to change this file.
namespace theme {

struct Colors {
    QColor bg      { 0xff, 0xff, 0xff };   // content background
    QColor panel   { 0xf6, 0xf6, 0xf4 };   // bars, panel headers, chart centre
    QColor panel2  { 0xeb, 0xeb, 0xe8 };   // hover, row separators
    QColor line    { 0xd6, 0xd6, 0xd2 };   // borders, grid lines
    QColor text    { 0x11, 0x11, 0x11 };
    QColor dim     { 0x44, 0x44, 0x44 };
    QColor faint   { 0x5f, 0x5f, 0x5f };   // labels, secondary text
    QColor accent  { 0x9a, 0x4f, 0x00 };   // selection, Asc, current period
    QColor accentBg{ 0xff, 0xed, 0xcc };
    QColor transit { 0x0a, 0x58, 0xb0 };   // transiting planets
    QColor good    { 0x12, 0x70, 0x3a };
    QColor bad     { 0xb4, 0x23, 0x18 };   // retrograde marker, warnings
    QColor hard    { 0xb4, 0x23, 0x18 };   // squares, oppositions
    QColor soft    { 0x0a, 0x58, 0xb0 };   // trines, sextiles
};

const Colors& colors();

void apply(QApplication& app);

QFont uiFont(double px = 12, bool bold = false);
QFont monoFont(double px = 12, bool bold = false);

// Small uppercase section caption ("CALCULATION").
QLabel* caption(const QString& text, QWidget* parent = nullptr);

} // namespace theme
