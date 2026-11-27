#pragma once

#include "HoverCard.h"

#include <QString>
#include <QWidget>
#include <vector>

// Vedic rashi-style chart in North Indian (diamond, houses fixed) or
// South Indian (grid, signs fixed) layout. Fills the whole widget (cells need not be square).
class IndianChartWidget : public QWidget {
    Q_OBJECT
public:
    enum class Style { North, South };

    struct Item {
        QString abbr;          // "Su"
        QString deg;           // "20°01'" (may be empty)
        QString note;          // "PAsh3" (nakshatra + pada; may be empty)
        int sign = 0;          // 0 = Aries
        bool retro = false;
        bool transit = false;  // drawn in the transit colour
        QString tag;           // small superscript after the name, e.g. dignity "Ex"
        bool tagBad = false;   // tag in the "hard" colour instead of the "good" one
        int id = -1;           // selection id (body index); -1 = not selectable
        CardData card;         // shown on hover
    };

    struct CenterLine {
        enum Role { Title, Caption, Text, Footer };
        QString text;
        Role role = Text;
    };

    explicit IndianChartWidget(QWidget* parent = nullptr);

    // ascLabel: shown in the lagna cell, e.g. "Asc 3°35'" or "Natal Asc".
    void setData(int ascSign, const QString& ascLabel, const std::vector<Item>& items,
                 const std::vector<CenterLine>& center);
    void setStyle(Style s) { m_style = s; update(); }
    Style chartStyle() const { return m_style; }
    // Transit-over-natal layout: items with transit = true go on the outer half of each sign box.
    void setSplit(bool on) { if (on != m_split) { m_split = on; update(); } }
    // Shaded signs with a small label (graha drishti of the selected planet).
    void setMarks(const std::vector<std::pair<int, QString>>& marks) { m_marks = marks; update(); }
    // Highlights items with this id (-1 = none).
    // item id, 100 + id for a transit (blue) item, -1 none
    void setSelected(int id) { if (id != m_selected) { m_selected = id; update(); } }

signals:
    void itemClicked(int id);   // item id, 100 + id for transit (blue) items

public:

    QSize sizeHint() const override { return { 640, 560 }; }
    QSize minimumSizeHint() const override { return { 320, 300 }; }

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    void paintNorth(QPainter& p, const QRectF& r);
    void paintSouth(QPainter& p, const QRectF& r);
    void paintCenter(QPainter& p, const QRectF& box, double scale);
    // Draws the planet lines into box; align = Qt::AlignLeft (South) or Qt::AlignHCenter (North).
    void drawItems(QPainter& p, const QRectF& box, const std::vector<const Item*>& items,
                   const QString& ascLabel, double scale, Qt::Alignment align);

    Style m_style = Style::South;
    int m_asc = 0;
    QString m_ascLabel;
    std::vector<Item> m_items;
    std::vector<CenterLine> m_center;

    bool m_split = false;
    std::vector<std::pair<int, QString>> m_marks;   // sign -> label
    int m_selected = -1;
    int m_hover = -1;                                 // index into m_items
    std::vector<std::pair<QRectF, int>> m_hits;       // line rect -> item index (from the last paint)
    int hitAt(const QPointF& pos) const;
};
