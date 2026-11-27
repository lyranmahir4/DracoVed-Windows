#include "MainWindow.h"

#include "ChartDataDialog.h"
#include "DashaTimeline.h"
#include "DateFormat.h"
#include "GocharaGraph.h"
#include "IndianChartWidget.h"
#include "Theme.h"
#include "WheelWidget.h"
#include "astro/Aspects.h"
#include "astro/Format.h"
#include "astro/Firdaria.h"
#include "astro/Gochara.h"
#include "astro/PlanetaryHours.h"
#include "geo/Geocoder.h"
#include "geo/TimeZoneDb.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTableWidget>
#include <QTimeZone>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <map>
#include <cmath>

using namespace astro;

// ---------------------------------------------------------------------------
// helpers

namespace {

constexpr int kRowH = 20;

double toJd(const QDateTime& dt, double offset)
{
    QDate d = dt.date();
    QTime t = dt.time();
    double hours = t.hour() + t.minute() / 60.0 + t.second() / 3600.0;
    return julianDayUt(d.year(), d.month(), d.day(), hours, offset);
}


QString yearsMonths(double years)
{
    int totalMonths = static_cast<int>(std::floor(years * 12.0 + 1e-6));
    int days = static_cast<int>((years * 12.0 - totalMonths) * 30.44);
    if (totalMonths >= 12) return QStringLiteral("%1y %2m").arg(totalMonths / 12).arg(totalMonths % 12);
    if (totalMonths > 0) return QStringLiteral("%1m %2d").arg(totalMonths).arg(days);
    return QStringLiteral("%1d").arg(days);
}

QString dms(double deg)
{
    int total = static_cast<int>(std::floor(deg * 3600.0 + 0.5));
    return QStringLiteral("%1°%2'%3\"").arg(total / 3600).arg((total / 60) % 60, 2, 10, QChar('0'))
        .arg(total % 60, 2, 10, QChar('0'));
}

bool isNode(Body b) { return b == Body::Rahu || b == Body::Ketu; }

QString shortName(Body b, bool western)
{
    if (western && b == Body::Rahu) return "NN";
    if (western && b == Body::Ketu) return "SN";
    return bodyShort(b);
}

QString aspectShort(AspectType t)
{
    switch (t) {
    case AspectType::Conjunction: return "Cnj";
    case AspectType::Sextile: return "Sxt";
    case AspectType::Square: return "Sqr";
    case AspectType::Trine: return "Tri";
    case AspectType::Quincunx: return "Qnx";
    case AspectType::Opposition: return "Opp";
    }
    return {};
}

QColor aspectTextColor(AspectType t)
{
    const auto& c = theme::colors();
    switch (t) {
    case AspectType::Square:
    case AspectType::Opposition: return c.hard;
    case AspectType::Conjunction: return c.text;
    default: return c.soft;
    }
}

QString speedText(double speed, bool showR)
{
    QString s = (speed < 0 ? QString::fromUtf8("−") : QStringLiteral("+")) + QString::number(std::fabs(speed), 'f', 3);
    return showR ? s + "R" : s;
}

QTableWidget* makeTable(const QStringList& headers)
{
    auto* t = new QTableWidget(0, headers.size());
    QStringList upper;
    for (const QString& h : headers) upper << h.toUpper();
    t->setHorizontalHeaderLabels(upper);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(kRowH);
    t->verticalHeader()->setMinimumSectionSize(kRowH);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setMinimumSectionSize(18);
    t->horizontalHeader()->setFixedHeight(kRowH);
    t->horizontalHeader()->setStretchLastSection(true);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::ExtendedSelection);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->setFrameShape(QFrame::NoFrame);
    t->setFocusPolicy(Qt::ClickFocus);
    t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setTextElideMode(Qt::ElideRight);

    // Ctrl+C copies the selected rows as tab-separated text (pastes into spreadsheets).
    auto* copy = new QAction(t);
    copy->setShortcut(QKeySequence::Copy);
    copy->setShortcutContext(Qt::WidgetShortcut);
    QObject::connect(copy, &QAction::triggered, t, [t] {
        QList<int> rows;
        for (const auto& r : t->selectionModel()->selectedRows()) rows << r.row();
        std::sort(rows.begin(), rows.end());
        QStringList lines;
        for (int r : rows) {
            QStringList cells;
            for (int c = 0; c < t->columnCount(); ++c)
                cells << (t->item(r, c) ? t->item(r, c)->text() : QString());
            lines << cells.join('\t');
        }
        QApplication::clipboard()->setText(lines.join('\n'));
    });
    t->addAction(copy);
    return t;
}

QTableWidgetItem* cell(const QString& text, bool mono = false, const QColor& color = {}, bool bold = false)
{
    auto* it = new QTableWidgetItem(text);
    QFont f = mono ? theme::monoFont(12, bold) : theme::uiFont(12, bold);
    it->setFont(f);
    if (color.isValid()) it->setForeground(color);
    return it;
}

// Columns sized to their contents; the flex columns share whatever width is left
// (and elide when the panel is narrow), so tables never need a horizontal scrollbar.
void fitColumns(QTableWidget* t, std::initializer_list<int> flex)
{
    QHeaderView* h = t->horizontalHeader();
    h->setStretchLastSection(false);
    for (int c = 0; c < t->columnCount(); ++c) {
        bool f = std::find(flex.begin(), flex.end(), c) != flex.end();
        h->setSectionResizeMode(c, f ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    }
}

// "Uttara Bhadrapada" -> "U.Bhadrapada"
QString compactNakshatra(const QString& n)
{
    if (n.startsWith("Purva ")) return "P." + n.mid(6);
    if (n.startsWith("Uttara ")) return "U." + n.mid(7);
    return n;
}

// Table sized exactly to its rows (no inner scrolling).
void fitHeight(QTableWidget* t)
{
    t->setFixedHeight(kRowH + t->rowCount() * kRowH + 2);
}

QWidget* segmented(const QStringList& labels, QList<QToolButton*>& out)
{
    auto* w = new QWidget;
    w->setObjectName("seg");
    w->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    auto* group = new QButtonGroup(w);
    group->setExclusive(true);
    for (const QString& l : labels) {
        auto* b = new QToolButton;
        b->setText(l);
        b->setCheckable(true);
        b->setAutoRaise(false);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        group->addButton(b);
        h->addWidget(b);
        out << b;
    }
    return w;
}

QWidget* controlRow(const QString& label, QWidget* w)
{
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);
    auto* l = new QLabel(label);
    l->setProperty("role", "faint");
    l->setFont(theme::uiFont(11));
    l->setFixedWidth(60);
    h->addWidget(l);
    h->addWidget(w, 1);
    return row;
}

QWidget* section(const QString& title, QLabel** captionOut = nullptr)
{
    auto* w = new QWidget;
    w->setObjectName("controlSection");
    w->setAttribute(Qt::WA_StyledBackground);
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(10, 8, 10, 9);
    v->setSpacing(6);
    QLabel* cap = theme::caption(title);
    v->addWidget(cap);
    if (captionOut) *captionOut = cap;
    return w;
}

QWidget* panelHeader(QHBoxLayout** layoutOut, int height = 26)
{
    auto* w = new QWidget;
    w->setObjectName("panelHeader");
    w->setAttribute(Qt::WA_StyledBackground);
    w->setFixedHeight(height);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(8, 0, 6, 0);
    h->setSpacing(8);
    *layoutOut = h;
    return w;
}

QLabel* stripField(QHBoxLayout* row, const QString& key, QLabel** keyOut = nullptr, bool mono = false)
{
    auto* w = new QWidget;
    w->setObjectName("field");
    w->setAttribute(Qt::WA_StyledBackground);
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(12, 3, 12, 3);
    v->setSpacing(0);
    QLabel* k = theme::caption(key);
    k->setFont(theme::uiFont(9.5, true));
    auto* val = new QLabel;
    val->setFont(mono ? theme::monoFont(12) : theme::uiFont(12));
    val->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(k);
    v->addWidget(val);
    row->addWidget(w);
    if (keyOut) *keyOut = k;
    return val;
}

} // namespace

// ---------------------------------------------------------------------------

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle("DracoVed");

    buildMenus();

    auto* central = new QWidget;
    auto* v = new QVBoxLayout(central);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    v->addWidget(buildDocBar());
    v->addWidget(buildInfoStrip());

    m_split = new QSplitter(Qt::Horizontal);
    m_split->setChildrenCollapsible(false);
    m_split->setHandleWidth(1);
    m_controls = buildControls();
    m_split->addWidget(m_controls);
    m_split->addWidget(buildCenter());
    m_infoPanel = buildInfoPanel();
    m_split->addWidget(m_infoPanel);
    m_split->setStretchFactor(0, 0);
    m_split->setStretchFactor(1, 1);
    m_split->setStretchFactor(2, 0);
    m_split->setSizes({ 236, 820, 470 });
    v->addWidget(m_split, 1);
    setCentralWidget(central);
    buildStatusBar();

    m_loading = true;
    loadSettings();
    syncControlsToZodiac();
    transitNow();

    // Re-open the charts that were open last time.
    QSettings s;
    const QStringList open = s.value("openCharts").toStringList();
    for (const QString& name : open) {
        int i = m_store.indexOf(name);
        if (i >= 0) openDoc(m_store.profiles()[i], m_store.profiles()[i].name);
    }
    if (m_docs.empty()) openDoc(ChartDataDialog::defaultProfile(), {});
    m_docTabs->setCurrentIndex(std::clamp(s.value("currentChart", 0).toInt(), 0, m_docTabs->count() - 1));
    m_loading = false;

    rebuildModeTabs();
    rebuildInfoTabs();
    recalc();

    if (!restoreGeometry(s.value("geometry").toByteArray()))
        resize(1560, 940);
    m_split->restoreState(s.value("splitter").toByteArray());
}

MainWindow::~MainWindow() = default;

void MainWindow::closeEvent(QCloseEvent* e)
{
    if (!m_noSave) saveSettings();
    e->accept();
}

// ---------------------------------------------------------------------------
// construction

void MainWindow::buildMenus()
{
    QMenuBar* mb = menuBar();

    auto add = [this](QMenu* m, const QString& text, const QKeySequence& key, auto slot) {
        QAction* a = m->addAction(text);
        if (!key.isEmpty()) a->setShortcut(key);
        connect(a, &QAction::triggered, this, slot);
        return a;
    };
    auto soon = [](QMenu* m, const QString& text) {
        QAction* a = m->addAction(text);
        a->setEnabled(false);
        a->setToolTip("Not built yet");
        return a;
    };

    // File
    QMenu* file = mb->addMenu("&File");
    add(file, "&New chart…", QKeySequence::New, [this] { showChartDialog(int(ChartDataDialog::Mode::New)); });
    add(file, "&Open chart…", QKeySequence::Open, [this] { showChartDialog(int(ChartDataDialog::Mode::Open)); });
    file->addSeparator();
    add(file, "&Save", QKeySequence::Save, [this] { saveCurrent(); });
    add(file, "Save &as new…", QKeySequence("Ctrl+Shift+S"), [this] { showChartDialog(int(ChartDataDialog::Mode::Edit)); });
    file->addSeparator();
    add(file, "&Close tab", QKeySequence("Ctrl+W"), [this] { closeDoc(m_docTabs->currentIndex()); });
    file->addSeparator();
    add(file, "E&xit", QKeySequence("Alt+F4"), [this] { close(); });

    // Edit
    QMenu* edit = mb->addMenu("&Edit");
    soon(edit, "Undo")->setShortcut(QKeySequence::Undo);
    soon(edit, "Redo")->setShortcut(QKeySequence("Ctrl+Y"));
    edit->addSeparator();
    add(edit, "&Copy positions", QKeySequence("Ctrl+Shift+C"), [this] { copyPositions(); });
    edit->addSeparator();
    add(edit, "Chart &data…", QKeySequence("Ctrl+E"), [this] { showChartDialog(int(ChartDataDialog::Mode::Edit)); });

    // View
    QMenu* view = mb->addMenu("&View");
    auto* zg = new QActionGroup(this);
    m_actSid = view->addAction("&Sidereal (Vedic)");
    m_actTrop = view->addAction("&Tropical (Western)");
    for (QAction* a : { m_actSid, m_actTrop }) { a->setCheckable(true); zg->addAction(a); }
    m_actSid->setShortcut(QKeySequence("Ctrl+1"));
    m_actTrop->setShortcut(QKeySequence("Ctrl+2"));
    connect(m_actSid, &QAction::triggered, this, [this] { setSidereal(true); });
    connect(m_actTrop, &QAction::triggered, this, [this] { setSidereal(false); });
    view->addSeparator();
    m_actControls = view->addAction("&Controls panel");
    m_actInfo = view->addAction("&Info panel");
    m_actStatus = view->addAction("Status &bar");
    m_actControls->setShortcut(QKeySequence("Ctrl+B"));
    m_actInfo->setShortcut(QKeySequence("Ctrl+J"));
    for (QAction* a : { m_actControls, m_actInfo, m_actStatus }) { a->setCheckable(true); a->setChecked(true); }
    connect(m_actControls, &QAction::toggled, this, [this](bool on) { m_controls->setVisible(on); });
    connect(m_actInfo, &QAction::toggled, this, [this](bool on) { m_infoPanel->setVisible(on); });
    connect(m_actStatus, &QAction::toggled, this, [this](bool on) { statusBar()->setVisible(on); });
    view->addSeparator();
    QMenu* dm = view->addMenu("&Date format");
    auto* dg = new QActionGroup(this);
    for (datefmt::Style st : { datefmt::Style::Long, datefmt::Style::Short, datefmt::Style::Numeric }) {
        QAction* a = dm->addAction(datefmt::styleExample(st));
        a->setCheckable(true);
        a->setData(int(st));
        dg->addAction(a);
        connect(a, &QAction::triggered, this, [this, st] { setDateStyle(int(st)); });
        m_dateActions << a;
    }

    // Chart (mode actions are rebuilt per zodiac)
    m_chartMenu = mb->addMenu("&Chart");

    // Window
    m_windowMenu = mb->addMenu("&Window");
    connect(m_windowMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildWindowMenu);
    rebuildWindowMenu();   // registers the shortcuts once

    // Help
    QMenu* help = mb->addMenu("&Help");
    add(help, "&Keyboard shortcuts", QKeySequence::HelpContents, [this] { showShortcuts(); });
    help->addSeparator();
    add(help, "&About DracoVed", QKeySequence(), [this] {
        QMessageBox::about(this, "About DracoVed",
                           QStringLiteral("<b>DracoVed %1</b><br>Astrology workbench.<br><br>"
                                          "Swiss Ephemeris (Moshier) · IANA tz %2 · Qt %3")
                               .arg(QApplication::applicationVersion(), geo::tzdbVersion(), qVersion()));
    });

    // Sidereal / Tropical switch in the menu bar's right corner.
    QList<QToolButton*> b;
    QWidget* seg = segmented({ "Sidereal", "Tropical" }, b);
    m_segSid = b[0];
    m_segTrop = b[1];
    m_segSid->setToolTip("Sidereal zodiac, Vedic techniques (Ctrl+1)");
    m_segTrop->setToolTip("Tropical zodiac, Western techniques (Ctrl+2)");
    seg->setFixedWidth(160);
    connect(m_segSid, &QToolButton::clicked, this, [this] { setSidereal(true); });
    connect(m_segTrop, &QToolButton::clicked, this, [this] { setSidereal(false); });
    auto* corner = new QWidget;
    auto* ch = new QHBoxLayout(corner);
    ch->setContentsMargins(0, 2, 6, 2);
    ch->addWidget(seg);
    mb->setCornerWidget(corner, Qt::TopRightCorner);
}

void MainWindow::rebuildWindowMenu()
{
    m_windowMenu->clear();
    QAction* next = m_windowMenu->addAction("&Next tab");
    next->setShortcut(QKeySequence("Ctrl+Tab"));
    connect(next, &QAction::triggered, this, [this] {
        if (m_docTabs->count() > 1) m_docTabs->setCurrentIndex((m_docTabs->currentIndex() + 1) % m_docTabs->count());
    });
    QAction* prev = m_windowMenu->addAction("&Previous tab");
    prev->setShortcut(QKeySequence("Ctrl+Shift+Tab"));
    connect(prev, &QAction::triggered, this, [this] {
        int n = m_docTabs->count();
        if (n > 1) m_docTabs->setCurrentIndex((m_docTabs->currentIndex() + n - 1) % n);
    });
    if (!m_docTabs) return;
    m_windowMenu->addSeparator();
    for (int i = 0; i < m_docTabs->count(); ++i) {
        QAction* a = m_windowMenu->addAction(m_docTabs->tabText(i));
        a->setCheckable(true);
        a->setChecked(i == m_docTabs->currentIndex());
        if (i < 9) a->setShortcut(QKeySequence(QStringLiteral("Alt+%1").arg(i + 1)));
        connect(a, &QAction::triggered, this, [this, i] { m_docTabs->setCurrentIndex(i); });
    }
}

QWidget* MainWindow::buildDocBar()
{
    auto* bar = new QWidget;
    bar->setObjectName("docBar");
    bar->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    m_docTabs = new QTabBar;
    m_docTabs->setObjectName("docTabs");
    m_docTabs->setTabsClosable(true);
    m_docTabs->setMovable(true);
    m_docTabs->setExpanding(false);
    m_docTabs->setDocumentMode(true);
    m_docTabs->setDrawBase(false);
    m_docTabs->setElideMode(Qt::ElideRight);
    m_docTabs->setUsesScrollButtons(true);
    h->addWidget(m_docTabs);

    auto* plus = new QToolButton;
    plus->setObjectName("iconButton");
    plus->setText("+");
    plus->setFont(theme::uiFont(15));
    plus->setFixedSize(28, 27);
    plus->setToolTip("Open a chart in a new tab (Ctrl+O)");
    connect(plus, &QToolButton::clicked, this, [this] { showChartDialog(int(ChartDataDialog::Mode::Open)); });
    h->addWidget(plus);
    h->addStretch();

    connect(m_docTabs, &QTabBar::currentChanged, this, [this](int) {
        rebuildWindowMenu();
        if (m_loading) return;
        recalc();
    });
    connect(m_docTabs, &QTabBar::tabCloseRequested, this, &MainWindow::closeDoc);
    connect(m_docTabs, &QTabBar::tabMoved, this, [this](int from, int to) {
        Doc d = m_docs[from];
        m_docs.erase(m_docs.begin() + from);
        m_docs.insert(m_docs.begin() + to, d);
        rebuildWindowMenu();
    });
    return bar;
}

QWidget* MainWindow::buildInfoStrip()
{
    auto* strip = new QWidget;
    strip->setObjectName("infoStrip");
    strip->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(strip);
    h->setContentsMargins(0, 0, 10, 0);
    h->setSpacing(0);
    m_fChart = stripField(h, "Chart");
    m_fChart->setFont(theme::uiFont(12.5, true));
    m_fBorn = stripField(h, "Born", nullptr, true);
    m_fZone = stripField(h, "Zone", nullptr, true);
    m_fPlace = stripField(h, "Place");
    m_fPlace->setTextFormat(Qt::RichText);
    m_fV1 = stripField(h, "Asc / Moon", &m_fK1, true);
    m_fV2 = stripField(h, "Dasha", &m_fK2, true);
    h->addStretch();

    auto* edit = new QPushButton("Chart data…");
    edit->setProperty("primary", true);
    edit->setToolTip("Edit birth data of this chart (Ctrl+E)");
    auto* nw = new QPushButton("New…");
    nw->setToolTip("New chart (Ctrl+N)");
    auto* op = new QPushButton("Open…");
    op->setToolTip("Open a saved chart (Ctrl+O)");
    for (QPushButton* b : { edit, nw, op }) {
        b->setFocusPolicy(Qt::NoFocus);
        h->addSpacing(6);
        h->addWidget(b);
    }
    connect(edit, &QPushButton::clicked, this, [this] { showChartDialog(int(ChartDataDialog::Mode::Edit)); });
    connect(nw, &QPushButton::clicked, this, [this] { showChartDialog(int(ChartDataDialog::Mode::New)); });
    connect(op, &QPushButton::clicked, this, [this] { showChartDialog(int(ChartDataDialog::Mode::Open)); });
    strip->setFixedHeight(40);
    return strip;
}

QWidget* MainWindow::buildControls()
{
    auto* panel = new QWidget;
    panel->setObjectName("controls");
    panel->setAttribute(Qt::WA_StyledBackground);
    auto* v = new QVBoxLayout(panel);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    QHBoxLayout* hh;
    QWidget* head = panelHeader(&hh);
    hh->addWidget(theme::caption("Controls"));
    hh->addStretch();
    auto* reset = new QToolButton;
    reset->setObjectName("iconButton");
    reset->setText("Reset");
    reset->setFont(theme::uiFont(11));
    reset->setToolTip("Reset calculation and display options to the defaults for this zodiac");
    connect(reset, &QToolButton::clicked, this, &MainWindow::resetControls);
    hh->addWidget(reset);
    v->addWidget(head);

    // Calculation
    QWidget* calc = section("Calculation");
    auto* cv = static_cast<QVBoxLayout*>(calc->layout());
    m_ayanamsa = new QComboBox;
    for (const auto& a : ayanamsaOptions()) m_ayanamsa->addItem(a.name, a.id);
    m_ayanamsa->setToolTip("Ayanamsa: the offset between the tropical and sidereal zodiacs");
    m_rowAyanamsa = controlRow("Ayanamsa", m_ayanamsa);
    cv->addWidget(m_rowAyanamsa);
    m_houses = new QComboBox;
    for (const auto& hs : houseSystemOptions()) m_houses->addItem(hs.name, QChar(hs.code));
    m_rowHouses = controlRow("Houses", m_houses);
    m_rowHouses->setToolTip("Sidereal (Vedic) charts always count whole signs from the Ascendant");
    cv->addWidget(m_rowHouses);
    QList<QToolButton*> nb;
    QWidget* nodeSeg = segmented({ "True", "Mean" }, nb);
    m_nodeTrue = nb[0];
    m_nodeMean = nb[1];
    m_nodeTrue->setToolTip("True (osculating) lunar node");
    m_nodeMean->setToolTip("Mean lunar node: always retrograde, moves smoothly");
    cv->addWidget(controlRow("Node", nodeSeg));
    m_natalOrb = new QDoubleSpinBox;
    m_natalOrb->setRange(1.0, 12.0);
    m_natalOrb->setSingleStep(0.5);
    m_natalOrb->setDecimals(1);
    m_natalOrb->setValue(8.0);
    m_natalOrb->setSuffix(QString::fromUtf8("°"));
    m_natalOrb->setFont(theme::monoFont(12));
    m_natalOrb->setToolTip(QString::fromUtf8("Orb for natal (and return chart) aspects: conjunctions and oppositions.\n"
                                             "The others scale with it: squares and trines 7/8, sextiles 5/8, quincunxes 3/8.\n"
                                             "Default 8° (squares/trines 7°, sextiles 5°, quincunxes 3°)."));
    m_rowNatalOrb = controlRow("Natal orb", m_natalOrb);
    cv->addWidget(m_rowNatalOrb);
    v->addWidget(calc);

    // Display
    QWidget* disp = section("Display");
    auto* dv = static_cast<QVBoxLayout*>(disp->layout());
    QList<QToolButton*> sb;
    QWidget* styleSeg = segmented({ "South", "North" }, sb);
    m_styleSouth = sb[0];
    m_styleNorth = sb[1];
    m_styleSouth->setChecked(true);
    m_styleSouth->setToolTip("South Indian chart: signs fixed in a 4×4 grid");
    m_styleNorth->setToolTip("North Indian chart: houses fixed in a diamond");
    m_rowStyle = controlRow("Style", styleSeg);
    dv->addWidget(m_rowStyle);
    m_chkNak = new QCheckBox("Nakshatra + pada in charts");
    m_chkDeg = new QCheckBox("Degrees in charts");
    m_chkOuter = new QCheckBox("Uranus, Neptune, Pluto");
    m_chkAspLines = new QCheckBox("Aspect lines in wheel");
    m_chkAspLines->setToolTip("Hover or select a planet to bring its aspects forward");
    m_chkNak->setChecked(true);
    m_chkDeg->setChecked(true);
    m_chkAspLines->setChecked(true);
    m_chkAspGlyphs = new QCheckBox("Aspect symbols on lines");
    m_chkAspGlyphs->setToolTip("The aspect's symbol in the middle of each line (square on a square line, and so on)");
    m_chkAspGlyphs->setChecked(true);
    for (QCheckBox* c : { m_chkNak, m_chkDeg, m_chkAspLines, m_chkAspGlyphs, m_chkOuter }) {
        c->setFont(theme::uiFont(11.5));
        dv->addWidget(c);
    }
    m_dateStyle = new QComboBox;
    for (datefmt::Style st : { datefmt::Style::Long, datefmt::Style::Short, datefmt::Style::Numeric })
        m_dateStyle->addItem(datefmt::styleExample(st), int(st));
    m_dateStyle->setToolTip("How dates are written everywhere in the app (also View > Date format)");
    dv->addWidget(controlRow("Dates", m_dateStyle));
    v->addWidget(disp);

    // Transit / reference time
    m_timeSection = section("Transit time", &m_timeCaption);
    auto* tv = static_cast<QVBoxLayout*>(m_timeSection->layout());
    auto* trow = new QHBoxLayout;
    trow->setSpacing(4);
    auto* back = new QToolButton;
    back->setObjectName("tb");
    back->setText("◀");
    back->setToolTip("Step back (Alt+Left)");
    auto* fwd = new QToolButton;
    fwd->setObjectName("tb");
    fwd->setText("▶");
    fwd->setToolTip("Step forward (Alt+Right)");
    m_transitTime = new QDateTimeEdit;
    m_transitTime->setLocale(QLocale::c());   // English month names, like the rest of the app
    m_transitTime->setDisplayFormat(datefmt::editFormat(true, false, datefmt::Width::Compact));
    m_transitTime->setDateRange(QDate(-3000, 1, 1), QDate(3000, 12, 31));
    m_transitTime->setFont(theme::monoFont(12));
    m_transitTime->setAlignment(Qt::AlignCenter);
    m_transitTime->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_transitTime->setToolTip("Local clock time of this computer.\nScroll the mouse wheel over a part (year, day, hour…) to change it.");
    trow->addWidget(back);
    trow->addWidget(m_transitTime, 1);
    trow->addWidget(fwd);
    tv->addLayout(trow);
    auto* srow = new QHBoxLayout;
    srow->setSpacing(4);
    m_step = new QComboBox;
    const QList<QPair<QString, QString>> steps = { { "Step 1 minute", "m1" }, { "Step 1 hour", "m60" },
                                                   { "Step 1 day", "d1" }, { "Step 1 week", "d7" },
                                                   { "Step 1 month", "M1" }, { "Step 1 year", "M12" } };
    for (const auto& s : steps) m_step->addItem(s.first, s.second);
    m_step->setCurrentIndex(2);
    auto* now = new QPushButton("Now");
    now->setToolTip("Set to the current time (Alt+0)");
    now->setFixedWidth(52);
    srow->addWidget(m_step, 1);
    srow->addWidget(now);
    tv->addLayout(srow);
    m_transitOrb = new QDoubleSpinBox;
    m_transitOrb->setRange(0.1, 10);
    m_transitOrb->setSingleStep(0.5);
    m_transitOrb->setDecimals(1);
    m_transitOrb->setValue(2.0);
    m_transitOrb->setSuffix("°");
    m_transitOrb->setFont(theme::monoFont(12));
    m_transitOrb->setToolTip("Largest orb for transit-to-natal aspects");
    m_rowOrb = controlRow("Orb", m_transitOrb);
    tv->addWidget(m_rowOrb);
    QList<QToolButton*> vb;
    QWidget* viewSeg = segmented({ "Only", "Over natal" }, vb);
    m_trOnly = vb[0];
    m_trOver = vb[1];
    m_trOver->setChecked(true);
    m_trOnly->setToolTip("Transits chart: transiting planets only");
    m_trOver->setToolTip("Transits chart: natal planets on the inner half of each sign,\ntransiting planets (blue) on the outer half");
    m_rowTrView = controlRow("Transits", viewSeg);
    tv->addWidget(m_rowTrView);
    v->addWidget(m_timeSection);
    v->addStretch();

    for (QComboBox* cb : { m_ayanamsa, m_houses, m_step, m_dateStyle }) {
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(6);
    }
    m_transitTime->setMinimumWidth(60);
    m_transitTime->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);

    // behaviour
    auto rc = [this] { if (!m_loading) recalc(); };
    connect(m_ayanamsa, &QComboBox::currentIndexChanged, this, rc);
    connect(m_houses, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading) return;
        char code = m_houses->currentData().toChar().toLatin1();
        (m_sidereal ? m_housesSid : m_housesTrop) = code;
        recalc();
    });
    for (QToolButton* b : { m_nodeTrue, m_nodeMean, m_styleSouth, m_styleNorth, m_trOnly, m_trOver })
        connect(b, &QToolButton::toggled, this, [this, rc](bool on) { if (on) rc(); });
    connect(m_chkNak, &QCheckBox::toggled, this, rc);
    connect(m_dateStyle, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (!m_loading && i >= 0) setDateStyle(m_dateStyle->itemData(i).toInt());
    });
    connect(m_chkDeg, &QCheckBox::toggled, this, rc);
    connect(m_chkAspLines, &QCheckBox::toggled, this, [this](bool on) {
        m_wheel->setShowAspects(on);
        m_chkAspGlyphs->setEnabled(on);
    });
    connect(m_chkAspGlyphs, &QCheckBox::toggled, this, [this](bool on) { m_wheel->setShowAspectGlyphs(on); });
    connect(m_chkOuter, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading) return;
        (m_sidereal ? m_outerSid : m_outerTrop) = on;
        recalc();
    });
    connect(m_transitTime, &QDateTimeEdit::dateTimeChanged, this, rc);
    connect(m_transitOrb, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (m_loading) return;
        outerOrbSlot() = v;
        recalc();
    });
    connect(m_natalOrb, &QDoubleSpinBox::valueChanged, this, rc);
    connect(back, &QToolButton::clicked, this, [this] { stepTransit(-1); });
    connect(fwd, &QToolButton::clicked, this, [this] { stepTransit(1); });
    connect(now, &QPushButton::clicked, this, &MainWindow::transitNow);

    auto* scroll = new QScrollArea;
    scroll->setWidget(panel);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumWidth(200);
    scroll->setMaximumWidth(340);
    return scroll;
}

QWidget* MainWindow::buildCenter()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    // mode tabs
    auto* modeBar = new QWidget;
    modeBar->setObjectName("modeBar");
    modeBar->setAttribute(Qt::WA_StyledBackground);
    modeBar->setFixedHeight(31);
    auto* mh = new QHBoxLayout(modeBar);
    mh->setContentsMargins(0, 0, 10, 0);
    mh->setSpacing(0);
    m_modeTabs = new QTabBar;
    m_modeTabs->setObjectName("modeTabs");
    m_modeTabs->setExpanding(false);
    m_modeTabs->setDrawBase(false);
    m_modeTabs->setDocumentMode(true);
    mh->addWidget(m_modeTabs);
    mh->addStretch();
    m_modeHint = new QLabel;
    m_modeHint->setProperty("role", "faint");
    m_modeHint->setFont(theme::uiFont(11));
    mh->addWidget(m_modeHint);
    v->addWidget(modeBar);
    connect(m_modeTabs, &QTabBar::currentChanged, this, [this](int i) {
        if (m_loading || i < 0) return;
        setMode(static_cast<Mode>(m_modeTabs->tabData(i).toInt()));
    });

    // sub tabs (divisional charts)
    m_subBar = new QWidget;
    m_subBar->setObjectName("subBar");
    m_subBar->setAttribute(Qt::WA_StyledBackground);
    auto* sh = new QHBoxLayout(m_subBar);
    sh->setContentsMargins(5, 0, 6, 0);
    m_subTabs = new QTabBar;
    m_subTabs->setObjectName("subTabs");
    m_subTabs->setExpanding(false);
    m_subTabs->setDrawBase(false);
    m_subTabs->setDocumentMode(true);
    const QList<QPair<QString, QString>> vargas = {
        { "D1 Rashi", "Birth chart" },
        { "D3 Drekkana", "Thirds of a sign: siblings, courage" },
        { "D7 Saptamsa", "Sevenths: children" },
        { "D9 Navamsa", "Ninths: marriage, dharma, strength of planets" },
        { "D10 Dasamsa", "Tenths: career" },
        { "D12 Dwadasamsa", "Twelfths: parents" },
        { "Moon", "Chandra lagna: the birth chart with houses counted from the Moon" },
    };
    for (int i = 0; i < vargas.size(); ++i) {
        m_subTabs->addTab(vargas[i].first);
        m_subTabs->setTabToolTip(i, vargas[i].second + QStringLiteral(" (Alt+Shift+%1)").arg(i + 1));
    }
    sh->addWidget(m_subTabs);
    sh->addStretch();
    v->addWidget(m_subBar);

    // return bar: Solar | Lunar, previous / next, now, natal overlay
    m_retBar = new QWidget;
    m_retBar->setObjectName("subBar");
    m_retBar->setAttribute(Qt::WA_StyledBackground);
    auto* rh = new QHBoxLayout(m_retBar);
    rh->setContentsMargins(8, 3, 8, 3);
    rh->setSpacing(6);
    QList<QToolButton*> kb;
    QWidget* kindSeg = segmented({ "Solar", "Lunar" }, kb);
    m_retSolar = kb[0];
    m_retLunar = kb[1];
    m_retSolar->setChecked(true);
    m_retSolar->setToolTip("Solar return: the Sun back at its birth position, once a year");
    m_retLunar->setToolTip("Lunar return: the Moon back at its birth position, about every 27.3 days");
    kindSeg->setFixedWidth(120);
    rh->addWidget(kindSeg);
    rh->addSpacing(8);
    // one joined control: [ ◀ Prev | Now | Next ▶ ]
    QList<QToolButton*> nb;
    QWidget* navSeg = segmented({ QString::fromUtf8("◀ Prev"), "Now", QString::fromUtf8("Next ▶") }, nb);
    for (QToolButton* b : nb) b->setCheckable(false);   // plain buttons, not a switch
    QToolButton* prev = nb[0];
    QToolButton* nowBtn = nb[1];
    QToolButton* next = nb[2];
    prev->setToolTip("Previous return (Alt+PgUp)");
    nowBtn->setToolTip("The return in effect right now (Alt+Home)");
    next->setToolTip("Next return (Alt+PgDown)");
    navSeg->setFixedWidth(190);
    m_retLabel = new QLabel;
    m_retLabel->setFont(theme::uiFont(12, true));
    m_retLabel->setMinimumWidth(10);
    m_retNowChip = new QLabel("current");
    m_retNowChip->setFont(theme::uiFont(10.5, true));
    m_retNowChip->setStyleSheet(QStringLiteral("color: %1; background: %2; padding: 1px 6px; border-radius: 3px;")
                                    .arg(theme::colors().accent.name(), theme::colors().accentBg.name()));
    m_retNowChip->setToolTip("This is the return in effect right now");
    rh->addWidget(navSeg);
    rh->addSpacing(8);
    rh->addWidget(m_retLabel);
    rh->addWidget(m_retNowChip);
    rh->addSpacing(12);
    auto* onLabel = new QLabel("In effect on");
    onLabel->setProperty("role", "faint");
    onLabel->setFont(theme::uiFont(11));
    rh->addWidget(onLabel);
    m_retDate = new QDateEdit;
    m_retDate->setCalendarPopup(true);
    m_retDate->setLocale(QLocale::c());
    m_retDate->setDisplayFormat(datefmt::editFormat(false, false, datefmt::Width::Compact));
    m_retDate->setFont(theme::monoFont(12));
    m_retDate->setDateRange(QDate(1800, 1, 1), QDate(2399, 12, 31));
    m_retDate->setToolTip("Pick or type a date to show the solar / lunar return in effect on that day.\n"
                          "Prev / Next / Now set it to the shown return's date.");
    rh->addWidget(m_retDate);
    connect(m_retDate, &QDateEdit::dateChanged, this, [this](const QDate& d) {
        if (!m_loading) returnOnDate(d);
    });
    rh->addStretch(1);
    auto* ovLabel = new QLabel("Overlay");
    ovLabel->setProperty("role", "faint");
    ovLabel->setFont(theme::uiFont(11));
    rh->addWidget(ovLabel);
    QList<QToolButton*> ob;
    QWidget* ovSeg = segmented({ "None", "Natal", "Transits" }, ob);
    m_ovNone = ob[0];
    m_ovNatal = ob[1];
    m_ovTransits = ob[2];
    m_ovNone->setChecked(true);
    m_ovNone->setToolTip("The return chart on its own");
    m_ovNatal->setToolTip("Natal planets with the return chart\n(South Indian: natal inside, return (blue) outside; wheel: natal on the outer ring)");
    m_ovTransits->setToolTip("Transits for the date in Controls > Transit time over the return chart\n"
                             "(South Indian: return inside, transits (blue) outside; wheel: transits on the outer ring)");
    ovSeg->setFixedWidth(190);
    rh->addWidget(ovSeg);
    v->addWidget(m_retBar);

    // progressions bar: Secondary | Solar arc, and what is shown
    m_progBar = new QWidget;
    m_progBar->setObjectName("subBar");
    m_progBar->setAttribute(Qt::WA_StyledBackground);
    {
        auto* ph = new QHBoxLayout(m_progBar);
        ph->setContentsMargins(8, 3, 8, 3);
        ph->setSpacing(6);
        QList<QToolButton*> pb;
        QWidget* pSeg = segmented({ "Secondary", "Solar arc" }, pb);
        m_progSec = pb[0];
        m_progArcBtn = pb[1];
        m_progSec->setChecked(true);
        m_progSec->setToolTip("Secondary progressions: a day after birth for each year of life.\n"
                              "Angles move by the solar arc (progressed Sun - natal Sun) from the natal MC.");
        m_progArcBtn->setToolTip("Solar arc directions: every natal point moved forward by the solar arc");
        pSeg->setFixedWidth(170);
        ph->addWidget(pSeg);
        ph->addSpacing(8);
        m_progLabel = new QLabel;
        m_progLabel->setFont(theme::uiFont(12, true));
        m_progLabel->setMinimumWidth(10);
        ph->addWidget(m_progLabel, 1);
        auto* hint = new QLabel(QString::fromUtf8("date: Controls › Transit time"));
        hint->setProperty("role", "faint");
        hint->setFont(theme::uiFont(11));
        ph->addWidget(hint);
        for (QToolButton* b : pb)
            connect(b, &QToolButton::toggled, this, [this](bool on) { if (on && !m_loading) recalc(); });
    }
    v->addWidget(m_progBar);

    // lunations bar: All | New | Full | Eclipses, previous / now / next
    m_lunBar = new QWidget;
    m_lunBar->setObjectName("subBar");
    m_lunBar->setAttribute(Qt::WA_StyledBackground);
    {
        auto* lh = new QHBoxLayout(m_lunBar);
        lh->setContentsMargins(8, 3, 8, 3);
        lh->setSpacing(6);
        QList<QToolButton*> fb;
        QWidget* fSeg = segmented({ "All", "New", "Full", "Eclipses" }, fb);
        m_lunAll = fb[0];
        m_lunNew = fb[1];
        m_lunFull = fb[2];
        m_lunEcl = fb[3];
        m_lunAll->setChecked(true);
        m_lunAll->setToolTip("New and full moons, eclipses included");
        m_lunNew->setToolTip("New moons and solar eclipses");
        m_lunFull->setToolTip("Full moons and lunar eclipses");
        m_lunEcl->setToolTip("Solar and lunar eclipses only");
        fSeg->setFixedWidth(230);
        lh->addWidget(fSeg);
        lh->addSpacing(8);
        QList<QToolButton*> nb2;
        QWidget* nSeg = segmented({ QString::fromUtf8("◀ Prev"), "Now", QString::fromUtf8("Next ▶") }, nb2);
        for (QToolButton* b : nb2) b->setCheckable(false);
        nb2[0]->setToolTip("Previous lunation (Alt+PgUp)");
        nb2[1]->setToolTip("The latest lunation before now (Alt+Home)");
        nb2[2]->setToolTip("Next lunation (Alt+PgDown)");
        nSeg->setFixedWidth(190);
        lh->addWidget(nSeg);
        lh->addSpacing(8);
        m_lunLabel = new QLabel;
        m_lunLabel->setFont(theme::uiFont(12, true));
        m_lunLabel->setMinimumWidth(10);
        lh->addWidget(m_lunLabel);
        m_lunNowChip = new QLabel("current");
        m_lunNowChip->setFont(theme::uiFont(10.5, true));
        m_lunNowChip->setStyleSheet(QStringLiteral("color: %1; background: %2; padding: 1px 6px; border-radius: 3px;")
                                        .arg(theme::colors().accent.name(), theme::colors().accentBg.name()));
        m_lunNowChip->setToolTip("The latest lunation of this kind before now");
        lh->addWidget(m_lunNowChip);
        lh->addStretch(1);
        connect(nb2[0], &QToolButton::clicked, this, [this] { stepLunation(-1); });
        connect(nb2[1], &QToolButton::clicked, this, &MainWindow::lunationNow);
        connect(nb2[2], &QToolButton::clicked, this, [this] { stepLunation(1); });
        for (QToolButton* b : fb)
            connect(b, &QToolButton::toggled, this, [this](bool on) { if (on && !m_loading) recalc(); });
    }
    v->addWidget(m_lunBar);
    connect(prev, &QToolButton::clicked, this, [this] { stepReturn(-1); });
    connect(next, &QToolButton::clicked, this, [this] { stepReturn(1); });
    connect(nowBtn, &QToolButton::clicked, this, &MainWindow::returnNow);
    connect(m_retSolar, &QToolButton::toggled, this, [this](bool on) { if (on && !m_loading) setReturnKind(ReturnKind::Solar); });
    connect(m_retLunar, &QToolButton::toggled, this, [this](bool on) { if (on && !m_loading) setReturnKind(ReturnKind::Lunar); });
    for (QToolButton* b : ob)
        connect(b, &QToolButton::toggled, this, [this](bool on) { if (on && !m_loading) recalc(); });
    connect(m_subTabs, &QTabBar::currentChanged, this, [this](int i) {
        if (m_loading) return;
        m_varga = static_cast<Varga>(i);
        fillCenter();
    });
    for (int i = 0; i < 7; ++i) {
        auto* a = new QAction(this);
        a->setShortcut(QKeySequence(QStringLiteral("Alt+Shift+%1").arg(i + 1)));
        connect(a, &QAction::triggered, this, [this, i] {
            if (m_sidereal && mode() == Natal) m_subTabs->setCurrentIndex(i);
        });
        addAction(a);
    }

    // chart header
    QHBoxLayout* hh;
    QWidget* head = panelHeader(&hh, 24);
    m_centerTitle = new QLabel;
    m_centerTitle->setFont(theme::uiFont(11.5, true));
    m_centerSub = new QLabel;
    m_centerSub->setProperty("role", "faint");
    m_centerSub->setFont(theme::monoFont(10.5));
    hh->addWidget(m_centerTitle);
    hh->addWidget(m_centerSub, 1);
    v->addWidget(head);

    m_centerStack = new QStackedWidget;
    m_chartStack = new QStackedWidget;
    m_indian = new IndianChartWidget;
    m_wheel = new WheelWidget;
    m_chartStack->addWidget(m_indian);
    m_chartStack->addWidget(m_wheel);
    connect(m_indian, &IndianChartWidget::itemClicked, this, &MainWindow::selectBody);
    // aspect-line settings (Western Transits): gear in the wheel's top-right corner
    m_wheelGear = new QToolButton;
    m_wheelGear->setText(QString::fromUtf8("\u2699"));
    {
        QFont gf = theme::uiFont(19);
        gf.setFamilies({ QStringLiteral("Segoe UI Symbol"), gf.family() });
        m_wheelGear->setFont(gf);
    }
    m_wheelGear->setAutoRaise(true);
    m_wheelGear->setCursor(Qt::PointingHandCursor);
    m_wheelGear->setPopupMode(QToolButton::InstantPopup);
    m_wheelGear->setStyleSheet("QToolButton::menu-indicator { image: none; width: 0; }");
    m_wheelGear->setToolTip("Aspect lines: transit to natal (solid), transit to transit (dashed)");
    auto* gearMenu = new QMenu(m_wheelGear);
    gearMenu->addSection("Aspect lines and Aspects tab");
    m_actLinesTN = gearMenu->addAction(QString::fromUtf8("Transit → natal  (solid lines)"));
    m_actLinesTT = gearMenu->addAction(QString::fromUtf8("Transit → transit  (dashed lines)"));
    for (QAction* a : { m_actLinesTN, m_actLinesTT }) {
        a->setCheckable(true);
        connect(a, &QAction::toggled, this, [this] { if (!m_loading) recalc(); });
    }
    m_actLinesTN->setChecked(true);
    m_wheelGear->setMenu(gearMenu);
    m_wheelGear->setVisible(false);
    m_wheel->setCornerWidget(m_wheelGear);
    connect(m_wheel, &WheelWidget::bodyClicked, this, [this](int id) {
        if (m_wheelFocus && id == (m_selOuter ? 100 + m_sel : m_sel)) {   // clicking the focused point again shows all aspects
            m_wheelFocus = false;
            refreshSelection();
        } else selectBody(id);
    });
    connect(m_wheel, &WheelWidget::emptyClicked, this, [this] {
        if (!m_wheelFocus) return;
        m_wheelFocus = false;
        refreshSelection();
    });
    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), m_wheel);
    esc->setContext(Qt::WindowShortcut);
    connect(esc, &QShortcut::activated, this, [this] {
        if (!m_wheelFocus) return;
        m_wheelFocus = false;
        refreshSelection();
    });
    m_centerStack->addWidget(m_chartStack);

    m_dashaTree = new QTreeWidget;
    m_dashaTree->setHeaderLabels({ "PERIOD", "START", "END", "LENGTH" });
    m_dashaTree->setFrameShape(QFrame::NoFrame);
    m_dashaTree->setUniformRowHeights(true);
    m_dashaTree->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_dashaTree->header()->setFixedHeight(kRowH);
    auto* dashaPage = new QWidget;
    auto* dpv = new QVBoxLayout(dashaPage);
    dpv->setContentsMargins(0, 8, 0, 0);
    dpv->setSpacing(6);
    m_dashaTimeline = new DashaTimeline;
    dpv->addWidget(m_dashaTimeline);
    dpv->addWidget(m_dashaTree, 1);
    m_centerStack->addWidget(dashaPage);
    m_centerStack->addWidget(buildGocharaPage());
    // clicking a bar selects the same period in the tree (the tree has three levels)
    connect(m_dashaTimeline, &DashaTimeline::selectionChanged, this, [this] {
        QTreeWidgetItem* it = m_dashaTree->topLevelItem(m_dashaTimeline->selected(0));
        for (int l = 1; it && l < 3; ++l) {
            it->setExpanded(true);
            it = it->child(m_dashaTimeline->selected(l));
        }
        if (it) {
            m_dashaTree->setCurrentItem(it);
            m_dashaTree->scrollToItem(it, QAbstractItemView::PositionAtCenter);
        }
    });
    v->addWidget(m_centerStack, 1);
    return w;
}

QWidget* MainWindow::buildInfoPanel()
{
    auto* w = new QWidget;
    w->setAttribute(Qt::WA_StyledBackground);
    w->setStyleSheet("background: " + theme::colors().bg.name());
    w->setMinimumWidth(340);
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    // selected-planet card
    auto* selHead = new QWidget;
    selHead->setObjectName("panelHeader");
    selHead->setAttribute(Qt::WA_StyledBackground);
    auto* sh = new QHBoxLayout(selHead);
    sh->setContentsMargins(10, 6, 8, 6);
    sh->setSpacing(10);
    m_selGlyph = new QLabel;
    m_selGlyph->setMinimumWidth(28);
    m_selGlyph->setStyleSheet("color: " + theme::colors().accent.name());
    auto* nameBox = new QVBoxLayout;
    nameBox->setSpacing(0);
    m_selName = new QLabel;
    m_selName->setFont(theme::uiFont(12, true));
    m_selFull = new QLabel;
    m_selFull->setFont(theme::monoFont(12));
    m_selFull->setStyleSheet("color: " + theme::colors().dim.name());
    nameBox->addWidget(m_selName);
    nameBox->addWidget(m_selFull);
    sh->addWidget(m_selGlyph);
    sh->addLayout(nameBox, 1);
    auto* copyBtn = new QToolButton;
    copyBtn->setObjectName("iconButton");
    copyBtn->setText("Copy");
    copyBtn->setFont(theme::uiFont(11));
    copyBtn->setToolTip("Copy these details as text");
    sh->addWidget(copyBtn);
    selHead->setFixedHeight(46);
    v->addWidget(selHead);
    connect(copyBtn, &QToolButton::clicked, this, [this] {
        const CardData card = selectedCard();
        QStringList lines { card.title + "  " + card.full };
        for (const auto& r : card.rows) lines << r.first + ": " + r.second;
        QApplication::clipboard()->setText(lines.join('\n'));
        statusBar()->showMessage(card.title + " details copied", 2500);
    });

    auto* grid = new QWidget;
    auto* g = new QGridLayout(grid);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(0);
    for (int i = 0; i < 10; ++i) {
        auto* cellW = new QWidget;
        cellW->setObjectName("selCell");
        cellW->setFixedHeight(kRowH);
        cellW->setAttribute(Qt::WA_StyledBackground);
        cellW->setStyleSheet(QStringLiteral("QWidget#selCell { border-bottom: 1px solid %1; %2 }")
                                 .arg(theme::colors().panel2.name(),
                                      i % 2 == 0 ? "border-right: 1px solid " + theme::colors().panel2.name() + ";" : QString()));
        auto* ch = new QHBoxLayout(cellW);
        ch->setContentsMargins(8, 0, 6, 0);
        ch->setSpacing(6);
        auto* k = new QLabel;
        k->setFixedWidth(62);
        k->setFont(theme::uiFont(11.5));
        k->setStyleSheet("color: " + theme::colors().faint.name());
        auto* val = new QLabel;
        val->setFont(theme::monoFont(11.5));
        val->setMinimumWidth(10);
        val->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        ch->addWidget(k);
        ch->addWidget(val, 1);
        g->addWidget(cellW, i / 2, i % 2);
        m_selKeys << k;
        m_selVals << val;
        m_selCells << cellW;
    }
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);
    v->addWidget(grid);
    v->addSpacing(4);

    m_posTable = makeTable({ "Pl" });
    m_posTable->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_posTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    v->addWidget(m_posTable);
    v->addSpacing(6);

    auto* tabBar = new QWidget;
    tabBar->setObjectName("infoTabBar");
    tabBar->setAttribute(Qt::WA_StyledBackground);
    tabBar->setFixedHeight(27);
    auto* th = new QHBoxLayout(tabBar);
    th->setContentsMargins(0, 0, 0, 0);
    m_infoTabs = new QTabBar;
    m_infoTabs->setObjectName("infoTabs");
    m_infoTabs->setExpanding(false);
    m_infoTabs->setDrawBase(false);
    m_infoTabs->setDocumentMode(true);
    th->addWidget(m_infoTabs);
    th->addStretch();
    v->addWidget(tabBar);

    m_infoStack = new QStackedWidget;
    // PageDasha
    auto* dashaPage = new QWidget;
    auto* dv = new QVBoxLayout(dashaPage);
    dv->setContentsMargins(0, 0, 0, 0);
    dv->setSpacing(0);
    m_dashaNow = makeTable({ "Lvl", "Lord", "From", "To", "Done" });
    m_dashaNow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_dashaNow->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    dv->addWidget(m_dashaNow);
    dv->addSpacing(6);
    m_dashaCols = makeTable({ "Maha", "Ends", "Antar", "Ends", "Pratyantar", "Ends" });
    m_dashaCols->setSelectionMode(QAbstractItemView::NoSelection);
    dv->addWidget(m_dashaCols, 1);
    m_infoStack->addWidget(dashaPage);
    // PageVTransits
    m_vTransitTable = makeTable({ "Pl", "Position", "Nakshatra", "H", "Speed" });
    m_infoStack->addWidget(m_vTransitTable);
    // PageAspects
    auto* aspPage = new QWidget;
    auto* av = new QVBoxLayout(aspPage);
    av->setContentsMargins(0, 0, 0, 0);
    av->setSpacing(0);
    m_chkMajorOnly = new QCheckBox("Only major aspects");
    m_chkMajorOnly->setFont(theme::uiFont(11));
    m_chkMajorOnly->setToolTip(QString::fromUtf8("Show only conjunction ☌, sextile ⚹, square □, trine △ and opposition ☍\n(hides the quincunx ⚻, here and on the wheel)"));
    m_chkMajorOnly->setContentsMargins(0, 0, 0, 0);
    auto* majRow = new QHBoxLayout;
    majRow->setContentsMargins(8, 3, 8, 3);
    majRow->addWidget(m_chkMajorOnly);
    majRow->addStretch(1);
    av->addLayout(majRow);
    m_aspTable = makeTable({ "P1", "Asp", "P2", "Orb", "A/S" });
    m_aspTable->setToolTip("Click a planet or angle to show its aspects");
    av->addWidget(m_aspTable, 1);
    // click P2 to pick the second point, anywhere else for the first
    connect(m_aspTable, &QTableWidget::cellClicked, this, [this](int row, int col) {
        if (m_loading) return;
        QTableWidgetItem* it = m_aspTable->item(row, col == 2 ? 2 : 0);
        if (it && it->data(Qt::UserRole).isValid()) selectBody(it->data(Qt::UserRole).toInt());
    });
    m_infoStack->addWidget(aspPage);
    connect(m_chkMajorOnly, &QCheckBox::toggled, this, [this](bool on) {
        m_wheel->setMajorOnly(on);   // the wheel's lines match the table and its totals
        if (!m_loading) fillAspects();
    });
    // PageWTransits
    m_wTransitTable = makeTable({ "Pl", "Position", "H", "Speed", "To natal" });
    m_infoStack->addWidget(m_wTransitTable);
    // PageCusps
    m_cuspTable = makeTable({ "H", "Cusp", "H", "Cusp" });
    m_infoStack->addWidget(m_cuspTable);
    // PageHouses
    m_houseTable = makeTable({ "H", "Sign", "Lord", "In", "Occupants", "Drishti from" });
    m_houseTable->horizontalHeaderItem(3)->setToolTip("House the lord sits in");
    m_houseTable->horizontalHeaderItem(5)->setToolTip("Planets casting graha drishti (full aspect) on this house");
    m_infoStack->addWidget(m_houseTable);
    // PageEvents
    auto* evPage = new QWidget;
    auto* ev = new QVBoxLayout(evPage);
    ev->setContentsMargins(0, 0, 0, 0);
    ev->setSpacing(0);
    m_eventCaption = new QLabel;
    m_eventCaption->setProperty("role", "faint");
    m_eventCaption->setFont(theme::uiFont(11));
    m_eventCaption->setContentsMargins(8, 4, 8, 4);
    ev->addWidget(m_eventCaption);
    m_eventTable = makeTable({ "Date", "Pl", "Event", "Natal H" });
    m_eventTable->horizontalHeaderItem(3)->setToolTip("House of that sign, counted from the natal ascendant");
    ev->addWidget(m_eventTable, 1);
    m_infoStack->addWidget(evPage);
    // PageReturn
    auto* retPage = new QWidget;
    auto* rv = new QVBoxLayout(retPage);
    rv->setContentsMargins(0, 0, 0, 0);
    rv->setSpacing(0);
    m_retCaption = new QLabel;
    m_retCaption->setProperty("role", "faint");
    m_retCaption->setFont(theme::uiFont(11));
    m_retCaption->setContentsMargins(8, 4, 8, 4);
    m_retCaption->setWordWrap(true);
    rv->addWidget(m_retCaption);
    m_retTable = makeTable({ "Pl" });
    rv->addWidget(m_retTable, 3);   // table and list share the height and scroll when it is short
    rv->addSpacing(6);
    m_retList = makeTable({ "Return", "Date (chart time zone)", "Age", "" });
    m_retList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_retList->setToolTip("Click a return to show it");
    rv->addWidget(m_retList, 2);
    m_infoStack->addWidget(retPage);
    // PageLunations
    auto* lunPage = new QWidget;
    auto* lv = new QVBoxLayout(lunPage);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(0);
    m_lunCaption = new QLabel;
    m_lunCaption->setProperty("role", "faint");
    m_lunCaption->setFont(theme::uiFont(11));
    m_lunCaption->setContentsMargins(8, 4, 8, 4);
    m_lunCaption->setWordWrap(true);
    lv->addWidget(m_lunCaption);
    m_lunTable = makeTable({ "Date (chart time zone)", "Lunation", "Moon", "Natal H", "" });
    m_lunTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_lunTable->setToolTip("Click a lunation to show it");
    lv->addWidget(m_lunTable, 1);
    m_infoStack->addWidget(lunPage);
    // PageVedha
    auto* vedhaPage = new QWidget;
    auto* vdv = new QVBoxLayout(vedhaPage);
    vdv->setContentsMargins(0, 0, 0, 0);
    vdv->setSpacing(0);
    m_vedhaCaption = new QLabel;
    m_vedhaCaption->setProperty("role", "faint");
    m_vedhaCaption->setFont(theme::uiFont(11));
    m_vedhaCaption->setContentsMargins(8, 4, 8, 4);
    m_vedhaCaption->setWordWrap(true);
    vdv->addWidget(m_vedhaCaption);
    m_vedhaTable = makeTable({ "Pl", "Sign", "From Mo", "House", "Vedha H", "Result" });
    m_vedhaTable->setToolTip(QString::fromUtf8(
        "Gochara vedha (Phaladeepika): a transit in a good house from the natal Moon sign gives its result\n"
        "unless another planet is in the matching vedha house. Sun–Saturn, Moon–Mercury and Rahu–Ketu\n"
        "never obstruct each other."));
    vdv->addWidget(m_vedhaTable, 1);
    m_infoStack->addWidget(vedhaPage);
    // PageHours
    auto* hoursPage = new QWidget;
    auto* hv = new QVBoxLayout(hoursPage);
    hv->setContentsMargins(0, 0, 0, 0);
    hv->setSpacing(0);
    auto* hrow = new QHBoxLayout;
    hrow->setContentsMargins(8, 4, 8, 4);
    m_hoursCaption = new QLabel;
    m_hoursCaption->setProperty("role", "faint");
    m_hoursCaption->setFont(theme::uiFont(11));
    m_hoursCaption->setWordWrap(true);
    hrow->addWidget(m_hoursCaption, 1);
    m_hoursPlaceBtn = new QPushButton(QString::fromUtf8("Place…"));
    m_hoursPlaceBtn->setToolTip("Where the hours are counted (sunrise and sunset of that place). Defaults to the chart's birth place.");
    connect(m_hoursPlaceBtn, &QPushButton::clicked, this, &MainWindow::chooseHoursPlace);
    hrow->addWidget(m_hoursPlaceBtn, 0, Qt::AlignTop);
    hv->addLayout(hrow);
    m_hoursTable = makeTable({ "", "#", "Ruler", "From", "To" });
    m_hoursTable->setSelectionMode(QAbstractItemView::NoSelection);
    hv->addWidget(m_hoursTable, 1);
    m_infoStack->addWidget(hoursPage);
    // PageFirdaria
    auto* firPage = new QWidget;
    auto* fv = new QVBoxLayout(firPage);
    fv->setContentsMargins(0, 0, 0, 0);
    fv->setSpacing(0);
    m_firCaption = new QLabel;
    m_firCaption->setProperty("role", "faint");
    m_firCaption->setFont(theme::uiFont(11));
    m_firCaption->setContentsMargins(8, 4, 8, 4);
    m_firCaption->setWordWrap(true);
    fv->addWidget(m_firCaption);
    m_firNow = makeTable({ "Lvl", "Lord", "From", "To", "Done" });
    m_firNow->setSelectionMode(QAbstractItemView::NoSelection);
    m_firNow->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    fv->addWidget(m_firNow);
    fv->addSpacing(6);
    m_firTree = new QTreeWidget;
    m_firTree->setHeaderLabels({ "PERIOD", "FROM", "TO", "AGE" });
    m_firTree->setFrameShape(QFrame::NoFrame);
    m_firTree->setUniformRowHeights(true);
    m_firTree->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_firTree->header()->setFixedHeight(kRowH);
    m_firTree->setToolTip("Firdar periods with their seven sub-periods; the running ones are highlighted");
    fv->addWidget(m_firTree, 1);
    m_infoStack->addWidget(firPage);
    connect(m_lunTable, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (m_loading || row < 0 || row >= static_cast<int>(m_lunList.size())) return;
        m_lunJd = m_lunList[row].jdUt;
        if (mode() != Lunations) setMode(Lunations);
        else recalc();
    });
    connect(m_retList, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (m_loading || row < 0 || row >= static_cast<int>(m_retListJd.size())) return;
        m_retJd = m_retListJd[row];
        recalc();
    });
    v->addWidget(m_infoStack, 1);

    // Clicking (or arrowing to) a row selects that planet everywhere.
    for (QTableWidget* t : { m_posTable, m_vTransitTable, m_wTransitTable, m_retTable, m_vedhaTable }) {
        connect(t, &QTableWidget::currentCellChanged, this, [this, t](int row, int, int, int) {
            if (m_syncSel || m_loading || row < 0 || !t->item(row, 0)) return;
            QVariant id = t->item(row, 0)->data(Qt::UserRole);
            // the Western Transits table lists the planets of the wheel's outer (transit) ring
            const bool outer = ((t == m_wTransitTable || t == m_vTransitTable || t == m_vedhaTable) && outerMode(mode()) && hasOuterRing())
                               || (t == m_posTable && vedicTransitView());
            if (id.isValid()) selectBody(id.toInt() + (outer ? 100 : 0));
        });
    }

    connect(m_infoTabs, &QTabBar::currentChanged, this, [this](int i) {
        if (i < 0) return;
        m_infoStack->setCurrentIndex(m_infoTabs->tabData(i).toInt());
        if (!m_loading) (m_sidereal ? m_infoTabSid : m_infoTabTrop) = i;
        // the return is only computed when it is on screen
        if (!m_loading && m_infoTabs->tabData(i).toInt() == PageReturn && m_retChartJd <= 0) recalc();
        if (!m_loading && m_infoTabs->tabData(i).toInt() == PageLunations) recalc();
    });
    return w;
}

void MainWindow::buildStatusBar()
{
    QStatusBar* sb = statusBar();
    sb->setSizeGripEnabled(false);
    auto* ready = new QLabel("● Ready");
    ready->setStyleSheet("color: " + theme::colors().good.name());
    sb->addWidget(ready);
    sb->addWidget(new QLabel("Swiss Ephemeris (Moshier)"));
    m_stCalc = new QLabel;
    sb->addWidget(m_stCalc);
    m_stJd = new QLabel;
    m_stJd->setFont(theme::monoFont(11));
    sb->addWidget(m_stJd);
    auto* tz = new QLabel(geo::tzdbReady() ? "tzdata " + geo::tzdbVersion() : "tzdata missing");
    sb->addPermanentWidget(tz);
}

// ---------------------------------------------------------------------------
// documents

MainWindow::Doc& MainWindow::doc() { return m_docs[std::max(0, m_docTabs->currentIndex())]; }
const MainWindow::Doc& MainWindow::doc() const { return m_docs[std::max(0, m_docTabs->currentIndex())]; }

void MainWindow::updateDocTab(int i)
{
    const Doc& d = m_docs[i];
    QString name = d.profile.name.isEmpty() ? QStringLiteral("Untitled") : d.profile.name;
    m_docTabs->setTabText(i, name + " · " + QString::number(d.profile.localTime.date().year()));
    m_docTabs->setTabToolTip(i, d.storedName.isEmpty() ? "Not saved (Ctrl+S to save)"
                                                       : d.profile.place);
    rebuildWindowMenu();
}

int MainWindow::findDocByStoredName(const QString& name) const
{
    for (size_t i = 0; i < m_docs.size(); ++i)
        if (!m_docs[i].storedName.isEmpty() && m_docs[i].storedName.compare(name, Qt::CaseInsensitive) == 0)
            return static_cast<int>(i);
    return -1;
}

void MainWindow::openDoc(const Profile& p, const QString& storedName)
{
    m_docs.push_back({ p, storedName });
    const bool was = m_loading;
    m_loading = true;
    int i = m_docTabs->addTab(QString());
    updateDocTab(i);
    m_docTabs->setCurrentIndex(i);
    m_loading = was;
    if (!m_loading) recalc();
}

void MainWindow::closeDoc(int index)
{
    if (index < 0 || index >= static_cast<int>(m_docs.size())) return;
    const bool was = m_loading;
    m_loading = true;
    m_docs.erase(m_docs.begin() + index);
    m_docTabs->removeTab(index);
    if (m_docs.empty()) {   // always keep one chart open
        m_docs.push_back({ ChartDataDialog::defaultProfile(), {} });
        m_docTabs->addTab(QString());
        updateDocTab(0);
    }
    m_loading = was;
    rebuildWindowMenu();
    recalc();
}

bool MainWindow::storeProfile(const Profile& p, const QString& previousName)
{
    if (p.name.isEmpty()) return false;
    const bool renamed = !previousName.isEmpty() && previousName.compare(p.name, Qt::CaseInsensitive) != 0;
    if (m_store.indexOf(p.name) >= 0 && (previousName.isEmpty() || renamed)) {
        if (QMessageBox::question(this, "Save chart", "A saved chart named \"" + p.name + "\" already exists. Replace it?")
            != QMessageBox::Yes)
            return false;
    }
    if (renamed) m_store.remove(previousName);
    m_store.upsert(p);
    if (!m_store.save()) {
        QMessageBox::warning(this, "Save chart", "Could not write " + m_store.filePath());
        return false;
    }
    // Other tabs showing the renamed chart follow the new name.
    for (Doc& d : m_docs)
        if (renamed && d.storedName.compare(previousName, Qt::CaseInsensitive) == 0) d.storedName = p.name;
    return true;
}

void MainWindow::showChartDialog(int modeInt)
{
    auto mode = static_cast<ChartDataDialog::Mode>(modeInt);
    ChartDataDialog dlg(m_store, mode, doc().profile, doc().storedName, this);
    if (dlg.exec() != QDialog::Accepted) return;

    const Profile p = dlg.profile();
    switch (dlg.action()) {
    case ChartDataDialog::Action::Open: {
        const QString name = dlg.pickedName();
        int existing = findDocByStoredName(name);
        if (existing >= 0) { m_docTabs->setCurrentIndex(existing); return; }
        int i = m_store.indexOf(name);
        if (i >= 0) openDoc(m_store.profiles()[i], m_store.profiles()[i].name);
        return;
    }
    case ChartDataDialog::Action::SaveAsNew:
        if (!storeProfile(p, {})) return;
        openDoc(p, p.name);
        return;
    case ChartDataDialog::Action::Apply:
        if (mode == ChartDataDialog::Mode::New) {
            if (!p.name.isEmpty() && !storeProfile(p, {})) return;
            openDoc(p, p.name);
        } else {
            Doc& d = doc();
            QString stored;
            if (!p.name.isEmpty()) {
                if (!storeProfile(p, dlg.loadedName())) return;
                stored = p.name;
            }
            d.profile = p;
            d.storedName = stored;
            updateDocTab(m_docTabs->currentIndex());
            recalc();
        }
        return;
    case ChartDataDialog::Action::None:
        return;
    }
}

void MainWindow::saveCurrent()
{
    Doc& d = doc();
    if (d.profile.name.isEmpty()) {   // needs a name first
        showChartDialog(int(ChartDataDialog::Mode::Edit));
        return;
    }
    if (storeProfile(d.profile, d.storedName)) {
        d.storedName = d.profile.name;
        updateDocTab(m_docTabs->currentIndex());
        statusBar()->showMessage("Saved " + d.profile.name, 2500);
    }
}

// ---------------------------------------------------------------------------
// zodiac, modes, controls

void MainWindow::setSidereal(bool on)
{
    if (on == m_sidereal && !m_loading) { syncControlsToZodiac(); return; }
    m_sidereal = on;
    syncControlsToZodiac();
    rebuildModeTabs();
    rebuildInfoTabs();
    if (!m_loading) recalc();
}

// Puts the zodiac-dependent controls (house system, outer planets, visible rows) in place.
void MainWindow::syncControlsToZodiac()
{
    const bool was = m_loading;
    m_loading = true;
    m_actSid->setChecked(m_sidereal);
    m_actTrop->setChecked(!m_sidereal);
    m_segSid->setChecked(m_sidereal);
    m_segTrop->setChecked(!m_sidereal);
    if (m_sidereal) m_housesSid = 'W';   // the Vedic charts, tables and cards all use whole-sign houses
    int hi = m_houses->findData(QChar::fromLatin1(m_sidereal ? m_housesSid : m_housesTrop));
    m_houses->setCurrentIndex(hi >= 0 ? hi : 0);
    m_chkOuter->setChecked(m_sidereal ? m_outerSid : m_outerTrop);
    m_rowAyanamsa->setVisible(m_sidereal);
    m_rowStyle->setVisible(m_sidereal);
    m_chkNak->setVisible(m_sidereal);
    m_chkDeg->setVisible(m_sidereal);
    m_chkAspLines->setVisible(!m_sidereal);
    m_chkAspGlyphs->setVisible(!m_sidereal);
    m_rowTrView->setVisible(m_sidereal);
    m_rowNatalOrb->setVisible(!m_sidereal);
    m_rowHouses->setVisible(!m_sidereal);
    m_loading = was;
}

void MainWindow::resetControls()
{
    const bool was = m_loading;
    m_loading = true;
    if (m_sidereal) {
        m_housesSid = 'W';
        m_outerSid = false;
        m_ayanamsa->setCurrentIndex(0);
        m_styleSouth->setChecked(true);
        m_chkNak->setChecked(true);
        m_chkDeg->setChecked(true);
    } else {
        m_housesTrop = 'P';
        m_outerTrop = true;
    }
    m_nodeTrue->setChecked(true);
    m_orbTr = 2.0;
    m_orbPr = 1.0;
    m_orbLn = 3.0;
    m_transitOrb->setValue(outerOrb());
    if (!m_sidereal) m_natalOrb->setValue(8.0);
    m_step->setCurrentIndex(2);
    m_loading = was;
    syncControlsToZodiac();
    recalc();
}

void MainWindow::rebuildModeTabs()
{
    struct M { Mode m; const char* label; bool built; };
    const std::vector<M> vedic = { { Natal, "Natal", true }, { Dasha, "Dasha", true }, { Transits, "Transits", true },
                                   { Returns, "Returns", true }, { Gochara, "Gochara", true }, { Lunations, "Lunations", true } };
    const std::vector<M> western = { { Natal, "Natal", true }, { Transits, "Transits", true },
                                     { Progressions, "Progressions", true }, { Returns, "Returns", true },
                                     { Lunations, "Lunations", true } };
    const auto& list = m_sidereal ? vedic : western;

    const bool was = m_loading;
    m_loading = true;
    while (m_modeTabs->count()) m_modeTabs->removeTab(0);
    m_chartMenu->clear();
    qDeleteAll(m_chartMenu->findChildren<QActionGroup*>(Qt::FindDirectChildrenOnly));
    m_modeActions.clear();
    auto* group = new QActionGroup(m_chartMenu);
    int current = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        int t = m_modeTabs->addTab(list[i].label);
        m_modeTabs->setTabData(t, list[i].m);
        m_modeTabs->setTabEnabled(t, list[i].built);
        const QString key = QStringLiteral("Ctrl+Alt+%1").arg(int(list[i].m) + 1);   // same key for a mode in both zodiacs
        m_modeTabs->setTabToolTip(t, list[i].built ? key : QStringLiteral("Not built yet"));
        if (list[i].m == mode()) current = t;

        QAction* a = m_chartMenu->addAction(list[i].label);
        a->setCheckable(true);
        a->setShortcut(QKeySequence(key));
        a->setEnabled(list[i].built);
        a->setChecked(list[i].m == mode());
        group->addAction(a);
        const Mode m = list[i].m;
        connect(a, &QAction::triggered, this, [this, m] { setMode(m); });
        m_modeActions << a;
    }
    m_modeTabs->setCurrentIndex(current);
    m_chartMenu->addSeparator();
    QAction* f = m_chartMenu->addAction("Step transit forward");
    f->setShortcut(QKeySequence("Alt+Right"));
    connect(f, &QAction::triggered, this, [this] { stepTransit(1); });
    QAction* b = m_chartMenu->addAction("Step transit back");
    b->setShortcut(QKeySequence("Alt+Left"));
    connect(b, &QAction::triggered, this, [this] { stepTransit(-1); });
    QAction* n = m_chartMenu->addAction("Set transit to now");
    n->setShortcut(QKeySequence("Alt+0"));
    connect(n, &QAction::triggered, this, &MainWindow::transitNow);
    m_chartMenu->addSeparator();
    const bool inReturns = mode() == Returns || mode() == Lunations;
    QAction* rp = m_chartMenu->addAction("Previous return / lunation");
    rp->setShortcut(QKeySequence("Alt+PgUp"));
    rp->setEnabled(inReturns);
    connect(rp, &QAction::triggered, this, [this] {
        if (mode() == Returns) stepReturn(-1);
        else if (mode() == Lunations) stepLunation(-1);
    });
    QAction* rn = m_chartMenu->addAction("Next return / lunation");
    rn->setShortcut(QKeySequence("Alt+PgDown"));
    rn->setEnabled(inReturns);
    connect(rn, &QAction::triggered, this, [this] {
        if (mode() == Returns) stepReturn(1);
        else if (mode() == Lunations) stepLunation(1);
    });
    QAction* rc = m_chartMenu->addAction("Current return / lunation");
    rc->setShortcut(QKeySequence("Alt+Home"));
    rc->setEnabled(inReturns);
    connect(rc, &QAction::triggered, this, [this] {
        if (mode() == Returns) returnNow();
        else if (mode() == Lunations) lunationNow();
    });
    m_returnActions = { rp, rn, rc };
    m_loading = was;
}

void MainWindow::setMode(Mode m)
{
    (m_sidereal ? m_vMode : m_wMode) = m;
    for (QAction* a : m_returnActions) a->setEnabled(m == Returns || m == Lunations);
    const bool was = m_loading;
    m_loading = true;
    for (int i = 0; i < m_modeTabs->count(); ++i)
        if (m_modeTabs->tabData(i).toInt() == m) m_modeTabs->setCurrentIndex(i);
    for (QAction* a : m_modeActions)
        a->setChecked(a->text() == m_modeTabs->tabText(m_modeTabs->currentIndex()));
    m_loading = was;
    if (m == Returns || m == Lunations) {
        const int page = m == Returns ? PageReturn : PageLunations;
        for (int i = 0; i < m_infoTabs->count(); ++i)
            if (m_infoTabs->tabData(i).toInt() == page) m_infoTabs->setCurrentIndex(i);
    }
    if (!m_loading) recalc();   // tables, card and info strip follow the mode (Returns shows the return chart)
}

void MainWindow::rebuildInfoTabs()
{
    struct T { InfoPage page; const char* label; };
    const std::vector<T> vedic = { { PageDasha, "Dasha" }, { PageHouses, "Houses" }, { PageVTransits, "Transits" },
                                   { PageVedha, "Vedha" }, { PageHours, "Hora" }, { PageEvents, "Upcoming" }, { PageReturn, "Return" },
                                   { PageLunations, "Lunations" } };
    const std::vector<T> western = { { PageAspects, "Aspects" }, { PageWTransits, "Transits" }, { PageHours, "Hours" }, { PageCusps, "Cusps" },
                                     { PageFirdaria, "Firdaria" },
                                     { PageReturn, "Return" }, { PageLunations, "Lunations" } };
    const auto& list = m_sidereal ? vedic : western;
    const bool was = m_loading;
    m_loading = true;
    while (m_infoTabs->count()) m_infoTabs->removeTab(0);
    for (const T& t : list) {
        int i = m_infoTabs->addTab(t.label);
        m_infoTabs->setTabData(i, t.page);
    }
    int want = std::clamp(m_sidereal ? m_infoTabSid : m_infoTabTrop, 0, m_infoTabs->count() - 1);
    m_infoTabs->setCurrentIndex(want);
    m_infoStack->setCurrentIndex(m_infoTabs->tabData(want).toInt());
    m_loading = was;
}

void MainWindow::stepTransit(int dir)
{
    const QString code = m_step->currentData().toString();
    const int n = code.mid(1).toInt() * dir;
    QDateTime t = m_transitTime->dateTime();
    switch (code[0].toLatin1()) {
    case 'm': t = t.addSecs(qint64(n) * 60); break;
    case 'd': t = t.addDays(n); break;
    default: t = t.addMonths(n); break;
    }
    m_transitTime->setDateTime(t);
}

void MainWindow::setDateStyle(int v)
{
    const datefmt::Style st = datefmt::styleFromInt(v);
    datefmt::setStyle(st);
    const bool was = m_loading;
    m_loading = true;   // the edit and combo below must not trigger recalculations of their own
    for (QAction* a : m_dateActions) a->setChecked(a->data().toInt() == int(st));
    const int ci = m_dateStyle->findData(int(st));
    if (ci >= 0) m_dateStyle->setCurrentIndex(ci);
    const QDateTime keep = m_transitTime->dateTime();
    m_transitTime->setDisplayFormat(datefmt::editFormat(true, false, datefmt::Width::Compact));
    m_transitTime->setDateTime(keep);
    const QDate keepRet = m_retDate->date();
    m_retDate->setDisplayFormat(datefmt::editFormat(false, false, datefmt::Width::Compact));
    m_retDate->setDate(keepRet);
    m_loading = was;
    if (!m_loading && !m_docs.empty()) recalc();
}

void MainWindow::transitNow()
{
    QDateTime now = QDateTime::currentDateTime();
    m_transitTime->setDateTime(QDateTime(now.date(), QTime(now.time().hour(), now.time().minute())));
}

// ---------------------------------------------------------------------------
// settings

void MainWindow::loadSettings()
{
    QSettings s;
    m_sidereal = s.value("ui/sidereal", true).toBool();
    m_hrSet = s.value("hours/set", false).toBool();
    m_hrPlace = s.value("hours/place").toString();
    m_hrTz = s.value("hours/timezone").toString();
    m_hrLat = s.value("hours/latitude", 0.0).toDouble();
    m_hrLon = s.value("hours/longitude", 0.0).toDouble();
    m_vMode = static_cast<Mode>(s.value("ui/vedicMode", Natal).toInt());
    m_wMode = static_cast<Mode>(s.value("ui/westernMode", Natal).toInt());
    if (m_vMode != Natal && m_vMode != Dasha && m_vMode != Transits && m_vMode != Returns && m_vMode != Gochara && m_vMode != Lunations)
        m_vMode = Natal;
    if (m_wMode != Natal && m_wMode != Transits && m_wMode != Progressions && m_wMode != Returns && m_wMode != Lunations) m_wMode = Natal;
    (s.value("ui/progMethod", 0).toInt() == 1 ? m_progArcBtn : m_progSec)->setChecked(true);
    {
        const int f = std::clamp(s.value("ui/lunationFilter", 0).toInt(), 0, 3);
        (f == 1 ? m_lunNew : f == 2 ? m_lunFull : f == 3 ? m_lunEcl : m_lunAll)->setChecked(true);
    }
    // ui/varga (v0.2) only knew D1 = 0 and D9 = 1
    const int oldVarga = s.value("ui/varga", 0).toInt() == 1 ? int(D9) : int(D1);
    m_varga = static_cast<Varga>(std::clamp(s.value("ui/vargaTab", oldVarga).toInt(), 0, int(MoonChart)));
    m_subTabs->setCurrentIndex(m_varga);
    auto houseCode = [&](const char* key, char def) {
        const QString v = s.value(key).toString();
        return v.isEmpty() ? def : v[0].toLatin1();
    };
    m_housesSid = houseCode("calc/housesSidereal", 'W');
    m_housesTrop = houseCode("calc/housesTropical", 'P');
    m_outerSid = s.value("display/outerSidereal", false).toBool();
    m_outerTrop = s.value("display/outerTropical", true).toBool();
    m_ayanamsa->setCurrentIndex(std::max(0, m_ayanamsa->findData(s.value("calc/ayanamsa", 1).toInt())));
    (s.value("calc/trueNode", true).toBool() ? m_nodeTrue : m_nodeMean)->setChecked(true);
    (s.value("display/northIndian", false).toBool() ? m_styleNorth : m_styleSouth)->setChecked(true);
    m_chkNak->setChecked(s.value("display/nakshatra", true).toBool());
    m_chkDeg->setChecked(s.value("display/degrees", true).toBool());
    m_chkAspLines->setChecked(s.value("display/aspectLines", true).toBool());
    m_chkAspGlyphs->setChecked(s.value("display/aspectGlyphs", true).toBool());
    m_chkAspGlyphs->setEnabled(m_chkAspLines->isChecked());
    setDateStyle(s.value("display/dateStyle", int(datefmt::Style::Long)).toInt());
    (s.value("display/transitOverNatal", true).toBool() ? m_trOver : m_trOnly)->setChecked(true);
    m_retKind = s.value("ui/returnKind", 0).toInt() == 1 ? ReturnKind::Lunar : ReturnKind::Solar;
    (m_retKind == ReturnKind::Lunar ? m_retLunar : m_retSolar)->setChecked(true);
    {
        // older versions stored a natal on/off switch
        const int ov = s.contains("display/returnOverlayMode") ? s.value("display/returnOverlayMode", 0).toInt()
                                                               : (s.value("display/returnOverlay", false).toBool() ? 1 : 0);
        (ov == OvTransits ? m_ovTransits : ov == OvNatal ? m_ovNatal : m_ovNone)->setChecked(true);
    }
    m_chkMajorOnly->setChecked(s.value("display/majorAspectsOnly", false).toBool());
    m_actLinesTN->setChecked(s.value("display/transitLinesToNatal", true).toBool());
    m_actLinesTT->setChecked(s.value("display/transitLinesToTransit", false).toBool());
    {
        const int y = QDate::currentDate().year();
        m_gFrom->setValue(s.value("gochara/fromYear", y - 5).toInt());
        m_gTo->setValue(s.value("gochara/toYear", y + 5).toInt());
        // default: Jupiter, Saturn, Rahu, Ketu
        const int defMask = (1 << int(Body::Jupiter)) | (1 << int(Body::Saturn)) | (1 << int(Body::Rahu)) | (1 << int(Body::Ketu));
        const int mask = s.value("gochara/planets", defMask).toInt();
        for (auto& [b, btn] : m_gPlanets) btn->setChecked(mask & (1 << int(b)));
        (s.value("gochara/fromLagna", false).toBool() ? m_gRefLagna : m_gRefMoon)->setChecked(true);
        (s.value("gochara/halving", false).toBool() ? m_gHalving : m_gLinear)->setChecked(true);
    }
    m_sel = std::clamp(s.value("ui/selected", 1).toInt(), 0, int(kMc));
    m_orbTr = s.value("calc/transitOrb", 2.0).toDouble();
    m_orbPr = s.value("calc/progressionOrb", 1.0).toDouble();
    m_orbLn = s.value("calc/lunationOrb", 3.0).toDouble();
    m_transitOrb->setValue(outerOrb());
    m_natalOrb->setValue(s.value("calc/natalOrb", 8.0).toDouble());
    m_step->setCurrentIndex(std::clamp(s.value("ui/step", 2).toInt(), 0, m_step->count() - 1));
    m_infoTabSid = s.value("ui/infoTabSidereal", 0).toInt();
    m_infoTabTrop = s.value("ui/infoTabTropical", 0).toInt();
    m_actControls->setChecked(s.value("ui/showControls", true).toBool());
    m_actInfo->setChecked(s.value("ui/showInfo", true).toBool());
    m_actStatus->setChecked(s.value("ui/showStatus", true).toBool());
}

void MainWindow::saveSettings() const
{
    QSettings s;
    s.setValue("ui/sidereal", m_sidereal);
    s.setValue("hours/set", m_hrSet);
    s.setValue("hours/place", m_hrPlace);
    s.setValue("hours/timezone", m_hrTz);
    s.setValue("hours/latitude", m_hrLat);
    s.setValue("hours/longitude", m_hrLon);
    s.setValue("ui/vedicMode", int(m_vMode));
    s.setValue("ui/westernMode", int(m_wMode));
    s.setValue("ui/vargaTab", int(m_varga));
    s.setValue("calc/housesSidereal", QString(QChar::fromLatin1(m_housesSid)));
    s.setValue("calc/housesTropical", QString(QChar::fromLatin1(m_housesTrop)));
    s.setValue("display/outerSidereal", m_outerSid);
    s.setValue("display/outerTropical", m_outerTrop);
    s.setValue("calc/ayanamsa", m_ayanamsa->currentData().toInt());
    s.setValue("calc/trueNode", m_nodeTrue->isChecked());
    s.setValue("display/northIndian", m_styleNorth->isChecked());
    s.setValue("display/nakshatra", m_chkNak->isChecked());
    s.setValue("display/degrees", m_chkDeg->isChecked());
    s.setValue("display/aspectLines", m_chkAspLines->isChecked());
    s.setValue("display/aspectGlyphs", m_chkAspGlyphs->isChecked());
    s.setValue("display/transitOverNatal", m_trOver->isChecked());
    s.setValue("display/dateStyle", int(datefmt::style()));
    s.setValue("ui/returnKind", m_retKind == ReturnKind::Lunar ? 1 : 0);
    s.setValue("ui/progMethod", m_progArcBtn->isChecked() ? 1 : 0);
    s.setValue("ui/lunationFilter", m_lunNew->isChecked() ? 1 : m_lunFull->isChecked() ? 2 : m_lunEcl->isChecked() ? 3 : 0);
    s.setValue("display/returnOverlayMode", int(retOverlay()));
    s.remove("display/returnOverlay");
    s.setValue("display/majorAspectsOnly", m_chkMajorOnly->isChecked());
    s.setValue("display/transitLinesToNatal", m_actLinesTN->isChecked());
    s.setValue("display/transitLinesToTransit", m_actLinesTT->isChecked());
    s.setValue("gochara/fromYear", m_gFrom->value());
    s.setValue("gochara/toYear", m_gTo->value());
    {
        int mask = 0;
        for (const auto& [b, btn] : m_gPlanets)
            if (btn->isChecked()) mask |= 1 << int(b);
        s.setValue("gochara/planets", mask);
    }
    s.setValue("gochara/fromLagna", m_gRefLagna->isChecked());
    s.setValue("gochara/halving", m_gHalving->isChecked());
    s.setValue("ui/selected", m_sel);
    s.setValue("calc/transitOrb", m_orbTr);
    s.setValue("calc/progressionOrb", m_orbPr);
    s.setValue("calc/lunationOrb", m_orbLn);
    s.setValue("calc/natalOrb", m_natalOrb->value());
    s.setValue("ui/step", m_step->currentIndex());
    s.setValue("ui/infoTabSidereal", m_infoTabSid);
    s.setValue("ui/infoTabTropical", m_infoTabTrop);
    s.setValue("ui/showControls", m_actControls->isChecked());
    s.setValue("ui/showInfo", m_actInfo->isChecked());
    s.setValue("ui/showStatus", m_actStatus->isChecked());
    QStringList open;
    for (const Doc& d : m_docs)
        if (!d.storedName.isEmpty()) open << d.storedName;
    s.setValue("openCharts", open);
    s.setValue("currentChart", m_docTabs->currentIndex());
    s.setValue("geometry", saveGeometry());
    s.setValue("splitter", m_split->saveState());
}

// ---------------------------------------------------------------------------
// calculation

Settings MainWindow::currentSettings() const
{
    Settings s;
    s.zodiac = m_sidereal ? Zodiac::Sidereal : Zodiac::Tropical;
    s.ayanamsa = m_ayanamsa->currentData().toInt();
    s.houseSystem = m_houses->currentData().toChar().toLatin1();
    s.trueNode = m_nodeTrue->isChecked();
    return s;
}

bool MainWindow::includeOuter() const { return m_chkOuter->isChecked(); }

double MainWindow::transitJd() const
{
    const QDateTime dt = m_transitTime->dateTime();
    const QDateTime utc = QDateTime(dt.date(), dt.time(), QTimeZone::LocalTime).toUTC();
    return toJd(utc, 0.0);
}

void MainWindow::recalc()
{
    if (m_docs.empty()) return;
    const Profile& p = doc().profile;
    const Settings s = currentSettings();
    m_natal = computeChart(toJd(p.localTime, p.utcOffset), p.latitude, p.longitude, s);
    m_transit = computeChart(transitJd(), p.latitude, p.longitude, s);

    // Vimshottari at the transit (reference) moment
    const double moonSid = m_natal.siderealLon(m_natal.get(Body::Moon).lon);
    m_dashas = vimshottari(m_natal.jdUt, moonSid);
    const double ref = m_transit.jdUt;
    m_mdNow = periodAt(m_dashas, ref);
    m_adNow = m_mdNow >= 0 ? periodAt(m_dashas[m_mdNow].sub, ref) : -1;
    m_pds.clear();
    m_pdNow = -1;
    if (m_adNow >= 0) {
        m_pds = vimshottariSub(m_dashas[m_mdNow].sub[m_adNow]);
        m_pdNow = periodAt(m_pds, ref);
    }

    // Progressions / Lunations: the outer chart is the progressed chart (for the Transit time)
    // or the lunation chart (cast for the birth place); dashas above still use the Transit time.
    if (mode() == Progressions) {
        const Progressed pr = progressChart(m_natal, transitJd(), p.latitude, p.longitude, progMethod());
        m_transit = pr.chart;
        m_progArc = pr.arc;
        m_progJd = pr.progJd;
    }
    if (lunationsNeeded()) computeLunation();
    if (mode() == Lunations) m_transit = computeChart(m_lun.jdUt, p.latitude, p.longitude, s);

    setWindowTitle((p.name.isEmpty() ? QStringLiteral("Untitled") : p.name) + " - DracoVed");
    m_timeCaption->setText((m_sidereal && mode() == Dasha ? QStringLiteral("Reference time")
                            : mode() == Progressions      ? QStringLiteral("Progressed to")
                                                          : QStringLiteral("Transit time")).toUpper()
                           + " · UTC" + geo::formatOffset(transitClockOffset()));
    m_timeCaption->setToolTip("The clock time of this computer (UTC" + geo::formatOffset(transitClockOffset())
                              + "). Charts in other time zones are converted.");

    // keep the selection valid (outer planets may be hidden; MC only exists in the Western table)
    if ((m_sel < kAsc && !includeOuter() && isOuter(static_cast<Body>(m_sel))) || (m_sel == kMc && m_sidereal))
        m_sel = static_cast<int>(Body::Moon);

    if (returnsNeeded()) computeReturn();   // before fillCenter, which draws the return chart

    // entering Vedic Transits: the card and the top table describe the transiting planet
    {
        const int view = (m_sidereal ? 100 : 0) + mode();
        if (view != m_selViewSeen && vedicTransitView() && m_sel < kAsc) m_selOuter = true;
        m_selViewSeen = view;
    }

    m_syncSel = true;
    fillInfoStrip();
    fillCenter();
    fillPositions();
    fillDashaPanel();
    fillTransitTables();
    fillCusps();
    fillReturnPanel();
    fillLunationPanel();
    fillVedha();
    fillHours();
    fillFirdaria();
    fillStatus();
    m_syncSel = false;
    refreshSelection();
}

void MainWindow::fillInfoStrip()
{
    const Profile& p = doc().profile;
    const Chart& c = m_natal;
    m_fChart->setText(p.name.isEmpty() ? QStringLiteral("Untitled") : p.name);
    m_fBorn->setText(datefmt::dateTime(p.localTime, true));
    m_fZone->setText("UTC" + geo::formatOffset(p.utcOffset) + (p.timezone.isEmpty() ? QString() : " " + p.timezone));
    const QString coords = QStringLiteral("%1%2 %3%4")
                               .arg(std::fabs(p.latitude), 0, 'f', 4).arg(p.latitude >= 0 ? 'N' : 'S')
                               .arg(std::fabs(p.longitude), 0, 'f', 4).arg(p.longitude >= 0 ? 'E' : 'W');
    m_fPlace->setText(p.place.toHtmlEscaped() + QStringLiteral(" &nbsp;<span style='font-family:Consolas; color:%1'>%2</span>")
                                                    .arg(theme::colors().faint.name(), coords));
    if (m_sidereal) {
        const bool ret = mode() == Returns && m_retChartJd > 0;
        const Chart& sc = shownChart();
        m_fK1->setText(ret ? "RETURN ASC / MOON" : "ASC / MOON");
        m_fV1->setText(formatLonShort(sc.asc) + " / " + formatLonShort(sc.get(Body::Moon).lon));
        m_fK2->setText("DASHA");
        QStringList chain;
        if (m_mdNow >= 0) chain << bodyShort(m_dashas[m_mdNow].lord);
        if (m_adNow >= 0) chain << bodyShort(m_dashas[m_mdNow].sub[m_adNow].lord);
        if (m_pdNow >= 0) chain << bodyShort(m_pds[m_pdNow].lord);
        m_fV2->setText(chain.isEmpty() ? QStringLiteral("—") : chain.join(" / "));
        m_fV2->setToolTip("Vimshottari periods running at the transit (reference) time");
    } else {
        const bool ret = mode() == Returns && m_retChartJd > 0;
        const Chart& sc = shownChart();
        m_fK1->setText(ret ? "RETURN ASC / MC" : "ASC / MC");
        m_fV1->setText(formatLonShort(sc.asc) + " / " + formatLonShort(sc.mc));
        m_fK2->setText(ret ? "RETURN SECT" : "SECT");
        // Day chart: Sun above the horizon, i.e. in houses 7-12 of a quadrant system.
        const double sunFromDesc = normDeg(sc.get(Body::Sun).lon - normDeg(sc.asc + 180));
        m_fV2->setText(sunFromDesc < 180 ? "Day" : "Night");
        m_fV2->setToolTip("Day chart when the Sun is above the horizon");
    }
}

void MainWindow::fillCenter()
{
    const Profile& p = doc().profile;
    const Chart& c = m_natal;
    const bool outer = includeOuter();
    const Mode m = mode();

    m_subBar->setVisible(m_sidereal && m == Natal);
    m_retBar->setVisible(m == Returns);
    // the transit orb only matters where transit-to-natal (or return-to-natal) aspects are drawn
    const bool twoCharts = outerMode(m) || (m == Returns && retOverlay() != OvNone);
    m_rowOrb->setVisible(!m_sidereal && twoCharts);
    // the natal orb only applies where a chart's own aspects are listed (natal, a return on its own);
    // views with a second chart use the Orb above for every line and table row
    m_rowNatalOrb->setVisible(!m_sidereal && !twoCharts);
    {
        const bool was = m_loading;
        m_loading = true;
        m_transitOrb->setValue(outerOrb());
        m_loading = was;
        const QString what = m == Progressions ? QStringLiteral("progressed") : m == Lunations ? QStringLiteral("lunation")
                           : m == Returns ? (retOverlay() == OvNatal ? QStringLiteral("natal-to-return") : QStringLiteral("transit-to-return"))
                                          : QStringLiteral("transit");
        if (QLabel* l = m_rowOrb->findChild<QLabel*>())
            l->setText(m == Progressions ? QStringLiteral("Prog orb") : m == Lunations ? QStringLiteral("Lun orb") : QStringLiteral("Transit orb"));
        m_transitOrb->setToolTip(QStringLiteral("Largest orb for %1 aspects: every line on the chart and every Aspects-tab row.\n"
                                                "Transits (and return overlays), Progressions and Lunations each keep their own value.").arg(what));
    }
    m_wheelGear->setVisible(!m_sidereal && outerMode(m));
    m_progBar->setVisible(!m_sidereal && m == Progressions);
    m_lunBar->setVisible(m == Lunations);
    {
        // view-specific tabs of the info panel: Return (Returns), Lunations (Lunations), Vedha and
        // Hours / Hora (Transits). Leaving the view while its tab is open falls back to the first
        // tab (Aspects / Dasha)
        const bool was = m_loading;
        m_loading = true;
        for (int i = 0; i < m_infoTabs->count(); ++i) {
            const int pg = m_infoTabs->tabData(i).toInt();
            bool on;
            switch (pg) {
            case PageLunations: on = m == Lunations; break;
            case PageReturn: on = m == Returns; break;
            case PageVedha: on = m_sidereal && m == Transits; break;
            case PageHours: on = m == Transits; break;
            case PageVTransits: on = !(m_sidereal && m == Transits); break;   // the top table lists the transits there
            case PageFirdaria: on = !m_sidereal && (m == Natal || m == Transits || m == Progressions || m == Returns); break;
            default: continue;
            }
            // switch first: hiding the current tab would move Qt to its neighbour
            if (!on && m_infoTabs->currentIndex() == i) m_infoTabs->setCurrentIndex(0);
            m_infoTabs->setTabVisible(i, on);
        }
        m_loading = was;
    }
    if (m == Returns) fillReturnBar();
    if (m == Lunations) fillLunationBar();
    {
        // the outer chart's words in the gear menu and on the info tab
        const QString w = outerWord();
        const QString W = w.left(1).toUpper() + w.mid(1);
        m_actLinesTN->setText(W + QString::fromUtf8(" → natal  (solid lines)"));
        m_actLinesTT->setText(W + QString::fromUtf8(" → ") + w + QStringLiteral("  (dashed lines)"));
        m_wheelGear->setToolTip(QStringLiteral("Aspect lines: %1 to natal (solid), %1 to %1 (dashed)").arg(w));
        const QString tab = m == Progressions ? QStringLiteral("Progressed") : m == Lunations ? QStringLiteral("Lunation") : QStringLiteral("Transits");
        for (int i = 0; i < m_infoTabs->count(); ++i) {
            const int pg = m_infoTabs->tabData(i).toInt();
            if (pg == PageWTransits || pg == PageVTransits) m_infoTabs->setTabText(i, tab);
        }
    }
    m_indian->setSplit(false);
    m_indian->setMarks(drishtiMarks());
    m_centerStack->setCurrentIndex(m_sidereal && m == Dasha ? 1 : m_sidereal && m == Gochara ? 2 : 0);
    m_chartStack->setCurrentIndex(m_sidereal ? 0 : 1);
    m_indian->setStyle(m_styleNorth->isChecked() ? IndianChartWidget::Style::North : IndianChartWidget::Style::South);

    const QString who = p.name.isEmpty() ? QStringLiteral("Untitled") : p.name;
    const QString place = p.place.section(',', 0, 0).trimmed();
    const QString born = datefmt::dateTime(p.localTime);
    const QString when = datefmt::dateTime(m_transitTime->dateTime());
    // with the clock zone, for views that also show chart-zone times (returns)
    const QString whenZ = when + " (UTC" + geo::formatOffset(transitClockOffset()) + ")";

    // mode hint (right of the mode tabs)
    const QString calc = m_sidereal
        ? QStringLiteral("Sidereal · %1 · %2").arg(m_ayanamsa->currentText(), m_houses->currentText())
        : QStringLiteral("Tropical · %1").arg(m_houses->currentText());
    if (m == Dasha) m_modeHint->setText("Vimshottari · 365.25-day year");
    else if (m == Gochara) m_modeHint->setText(QStringLiteral("Moorthy Nirnaya · Gochar Phaladeepika · ") + m_ayanamsa->currentText());
    else if (m == Transits) m_modeHint->setText("Moment set in the Controls panel");
    else if (m == Progressions)
        m_modeHint->setText(progMethod() == ProgMethod::Secondary ? QStringLiteral("Secondary · a day for a year · angles by solar arc")
                                                                  : QStringLiteral("Solar arc directions · every point + the solar arc"));
    else if (m == Lunations) m_modeHint->setText((m_sidereal ? QStringLiteral("Sidereal · ") : QStringLiteral("Tropical · ")) + "cast for the birth place");
    else if (m == Returns) m_modeHint->setText((m_sidereal ? QStringLiteral("Sidereal (varshaphal) · ") : QStringLiteral("Tropical · ")) + "cast for the birth place");
    else m_modeHint->setText(calc);

    if (!m_sidereal) {
        std::map<int, CardData> cards;
        for (const BodyPos& b : c.bodies) {
            cards[static_cast<int>(b.body)] = natalCard(static_cast<int>(b.body));
            if (outerMode(m)) cards[100 + static_cast<int>(b.body)] = transitCard(static_cast<int>(b.body));
        }
        cards[WheelWidget::kAsc] = natalCard(kAsc);
        cards[WheelWidget::kMc] = natalCard(kMc);
        m_wheel->setCards(cards);
        m_wheel->setShowAspects(m_chkAspLines->isChecked());
        m_wheel->setShowAspectGlyphs(m_chkAspGlyphs->isChecked());
        m_wheel->setMajorOnly(m_chkMajorOnly->isChecked());
        m_wheel->setCornerInfo({});
        // chart names for the aspect-line hover card
        if (m == Returns && m_retChartJd > 0) {
            const RetOverlay ov = retOverlay();
            m_wheel->setChartNames(QStringLiteral("return"), ov == OvNatal ? QStringLiteral("natal")
                                                           : ov == OvTransits ? QStringLiteral("transit") : QString());
        } else {
            m_wheel->setChartNames(QStringLiteral("natal"), outerMode(m) ? outerWord() : QString());
        }
        if (m == Returns && m_retChartJd > 0) {
            const Chart& r = m_return;
            const RetOverlay ov = retOverlay();
            const double orb = outerOrb();
            std::map<int, CardData> rc;
            for (const BodyPos& b : r.bodies) {
                const int id = static_cast<int>(b.body);
                rc[id] = returnCard(id);
                if (ov == OvNatal) rc[100 + id] = natalCard(id);
                if (ov == OvTransits) rc[100 + id] = returnTransitCard(id);
            }
            rc[WheelWidget::kAsc] = returnCard(kAsc);
            rc[WheelWidget::kMc] = returnCard(kMc);
            m_wheel->setCards(rc);
            m_centerTitle->setText(m_retKind == ReturnKind::Solar ? "Solar return" : "Lunar return");
            QString sub = returnStamp(m_retJd) + " · " + m_houses->currentText();
            if (ov == OvNatal) sub += " · natal on the outer ring";
            if (ov == OvTransits) {
                sub += " · transits " + whenZ + " on the outer ring";
                if (m_transit.jdUt < m_retJd || m_transit.jdUt >= m_retNextJd) sub += " (outside this return's period)";
            }
            m_centerSub->setText(sub);
            // the return moment, large, in the empty corner beside the wheel
            WheelWidget::CornerInfo ci;
            const bool solar = m_retKind == ReturnKind::Solar;
            const double nowJd = toJd(QDateTime::currentDateTimeUtc(), 0.0);
            const int ageNow = static_cast<int>(std::floor((m_retJd - c.jdUt) / 365.2564 + (solar ? 0.5 : 0.0)));
            ci.kicker = solar ? QStringLiteral("Solar return") : QStringLiteral("Lunar return");
            ci.headline = solar ? QString::number(jdToYear(m_retJd, profileOffsetAt(m_retJd)))
                                : "#" + QString::number(static_cast<int>(std::floor((m_retJd - c.jdUt) / returnPeriodDays(m_retKind) + 0.5)));
            ci.current = nowJd >= m_retJd && nowJd < m_retNextJd;
            ci.lines = { returnStamp(m_retJd),
                         QStringLiteral("age %1  ·  until %2").arg(ageNow).arg(datefmt::jd(m_retNextJd, profileOffsetAt(m_retNextJd), true)) };
            if (solar) {
                // positions of the year lord are in the Return tab (right panel), not here
                const Profection pf = profection();
                const QString ord = QString::number(pf.house) + (pf.house == 1 ? "st" : pf.house == 2 ? "nd" : pf.house == 3 ? "rd" : "th");
                ci.rowsTitle = "Profection year";
                ci.rows = {
                    { "House", ord + " · " + signName(pf.sign) },
                    { "Year lord", bodyName(pf.lord) },
                };
            }
            m_wheel->setCornerInfo(ci);
            if (ov != OvNone) {
                const Chart& o = ov == OvNatal ? c : m_transit;
                m_wheel->setData(r, o, transitAspects(o, r, outer, orb), outer);
                m_wheel->setAngleAspects(angleAspects(o, r.asc, r.mc, outer, 1.0, orb));
                m_wheel->setLineLegend(true, false, ov == OvNatal ? QStringLiteral("natal") : QStringLiteral("transit"));
            } else {
                m_wheel->setData(r, std::nullopt, natalAspects(r, outer, natalOrbScale()), outer);
                m_wheel->setAngleAspects(angleAspects(r, r.asc, r.mc, outer, natalOrbScale()));
            }
            return;
        }
        if (outerMode(m)) {
            const QString w = outerWord();
            const bool tn = m_actLinesTN->isChecked(), tt = m_actLinesTT->isChecked();
            const double orb = outerOrb();
            QStringList lines;
            if (tn) lines << w + QString::fromUtf8(" → natal");
            if (tt) lines << w + QString::fromUtf8(" → ") + w;
            const QString tail = " · natal houses · orb " + QString::number(orb, 'f', 1) + QString::fromUtf8("° · lines: ")
                                 + (lines.isEmpty() ? QStringLiteral("none (gear, top right)") : lines.join(" + "));
            WheelWidget::CornerInfo ci;
            const double nowJd = toJd(QDateTime::currentDateTimeUtc(), 0.0);
            if (m == Progressions) {
                const bool sec = progMethod() == ProgMethod::Secondary;
                m_centerTitle->setText(sec ? "Secondary progressions" : "Solar arc directions");
                m_centerSub->setText(when + tail);
                const double age = (transitJd() - c.jdUt) / kTropicalYearDays;
                ci.kicker = sec ? QStringLiteral("Progressed") : QStringLiteral("Solar arc");
                ci.headline = QStringLiteral("age %1").arg(age, 0, 'f', 1);
                ci.lines = { "for " + when,
                             sec ? "chart of " + datefmt::jd(m_progJd, profileOffsetAt(m_progJd), true)
                                 : "arc " + formatDeg(std::fabs(m_progArc)) };
                ci.rowsTitle = sec ? QStringLiteral("Progressed") : QStringLiteral("Directed");
                ci.rows = { { "Sun", formatLonShort(m_transit.get(Body::Sun).lon) },
                            { "Moon", formatLonShort(m_transit.get(Body::Moon).lon) },
                            { "Asc", formatLonShort(m_transit.asc) },
                            { "MC", formatLonShort(m_transit.mc) },
                            { "Solar arc", formatDeg(std::fabs(m_progArc)) } };
            } else if (m == Lunations) {
                const double moon = m_transit.get(Body::Moon).lon;
                m_centerTitle->setText(lunationName(m_lun));
                m_centerSub->setText(returnStamp(m_lun.jdUt) + tail);
                ci.kicker = lunationName(m_lun);
                ci.headline = formatLonShort(moon);
                ci.current = nowJd >= m_lun.jdUt && nowJd < m_lunNextJd;
                ci.lines = { returnStamp(m_lun.jdUt), QStringLiteral("natal house %1").arg(c.houseOf(moon)) };
                ci.rowsTitle = "Lights";
                ci.rows = { { "Sun", formatLonShort(m_transit.get(Body::Sun).lon) + "  H" + QString::number(c.houseOf(m_transit.get(Body::Sun).lon)) },
                            { "Moon", formatLonShort(moon) + "  H" + QString::number(c.houseOf(moon)) } };
                if (m_lun.eclipse != Eclipse::None)
                    ci.rows.push_back({ "Greatest", datefmt::jd(m_lun.eclipseJd, profileOffsetAt(m_lun.eclipseJd), true, datefmt::Width::Compact) });
            } else {
                m_centerTitle->setText("Transits");
                m_centerSub->setText(when + tail);
            }
            m_wheel->setCornerInfo(ci);
            m_wheel->setData(c, m_transit, tn ? transitAspects(m_transit, c, outer, orb) : std::vector<Aspect> {}, outer);
            m_wheel->setAngleAspects(tn ? angleAspects(m_transit, c.asc, c.mc, outer, 1.0, orb) : std::vector<AngleAspect> {});
            if (tt) m_wheel->setOuterAspects(natalAspects(m_transit, outer, 1.0, orb));
            m_wheel->setLineLegend(tn, tt, w);
        } else {
            m_centerTitle->setText("Natal");
            m_centerSub->setText("tropical · " + m_houses->currentText() + " · " + born + " " + place);
            m_wheel->setData(c, std::nullopt, natalAspects(c, outer, natalOrbScale()), outer);
            m_wheel->setAngleAspects(angleAspects(c, c.asc, c.mc, outer, natalOrbScale()));
        }
        return;
    }

    const double moonSid = c.siderealLon(c.get(Body::Moon).lon);
    const NakshatraInfo moonNak = nakshatraOf(moonSid);

    if (m == Returns && m_retChartJd > 0) {
        const Chart& r = m_return;
        const RetOverlay ov = retOverlay();
        const bool overlay = ov == OvNatal;      // natal inside, return outside
        const bool trOverlay = ov == OvTransits; // return inside, transits outside
        const bool solar = m_retKind == ReturnKind::Solar;
        const double rAscSid = r.siderealLon(r.asc);
        const int rAsc = static_cast<int>(rAscSid / 30.0);
        std::vector<IndianChartWidget::Item> items;
        if (overlay) {
            for (const BodyPos& b : c.bodies) {
                if (!outer && isOuter(b.body)) continue;
                const double sid = c.siderealLon(b.lon);
                IndianChartWidget::Item it;
                it.abbr = bodyShort(b.body);
                it.sign = static_cast<int>(sid / 30.0);
                it.retro = b.retro() && !isNode(b.body);
                it.id = static_cast<int>(b.body);
                it.card = natalCard(it.id);
                if (m_chkDeg->isChecked()) it.deg = formatDeg(std::fmod(sid, 30.0));
                items.push_back(it);
            }
        }
        for (const BodyPos& b : r.bodies) {
            if (!outer && isOuter(b.body)) continue;
            const double sid = r.siderealLon(b.lon);
            IndianChartWidget::Item it;
            it.abbr = bodyShort(b.body);
            it.sign = static_cast<int>(sid / 30.0);
            it.retro = b.retro() && !isNode(b.body);
            it.transit = overlay;   // outer half (blue) when the natal chart is shown too
            it.id = static_cast<int>(b.body);
            it.card = returnCard(it.id);
            if (m_chkDeg->isChecked()) it.deg = formatDeg(std::fmod(sid, 30.0));
            if (m_chkNak->isChecked() && ov == OvNone) {
                const NakshatraInfo n = nakshatraOf(sid);
                it.note = nakshatraShort(n.index) + QString::number(n.pada);
            }
            const Dignity dg = dignityOf(b.body, sid);
            if (dg != Dignity::None) {
                it.tag = dignityShort(dg);
                it.tagBad = dg == Dignity::Debilitated;
            }
            items.push_back(it);
        }
        if (trOverlay) {
            for (const BodyPos& b : m_transit.bodies) {
                if (!outer && isOuter(b.body)) continue;
                const double sid = m_transit.siderealLon(b.lon);
                IndianChartWidget::Item it;
                it.abbr = bodyShort(b.body);
                it.sign = static_cast<int>(sid / 30.0);
                it.retro = b.retro() && !isNode(b.body);
                it.transit = true;   // outer half, blue
                it.id = static_cast<int>(b.body);
                it.card = returnTransitCard(it.id);
                if (m_chkDeg->isChecked()) it.deg = formatDeg(std::fmod(sid, 30.0));
                items.push_back(it);
            }
        }
        // Muntha (Tajika): moves one sign a year from the natal ascendant
        // completed years; a solar return falls on the birthday, so round to the nearest year there
        const int age = static_cast<int>(std::floor((m_retJd - c.jdUt) / 365.2564 + (solar ? 0.5 : 0.0)));
        const int natalAscSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
        const int muntha = ((natalAscSign + age) % 12 + 12) % 12;
        if (solar) {
            IndianChartWidget::Item mu;
            mu.abbr = "Mu";
            mu.sign = muntha;
            mu.card.title = "Muntha";
            mu.card.full = signName(muntha) + " · H" + QString::number((muntha - rAsc + 12) % 12 + 1);
            mu.card.rows.push_back({ "Lord", bodyName(signLord(muntha)) });
            mu.card.rows.push_back({ "Rule", QStringLiteral("natal Asc sign + %1 years").arg(age) });
            items.push_back(mu);
        }
        m_indian->setSplit(ov != OvNone);
        const QString name = solar ? QStringLiteral("Solar return %1").arg(jdToYear(m_retJd, profileOffsetAt(m_retJd)))
                                   : QStringLiteral("Lunar return");
        m_centerTitle->setText(solar ? "Varshaphal (solar return)" : "Lunar return");
        QString sub = returnStamp(m_retJd);
        if (overlay) sub += " · natal inside, return (blue) outside";
        if (trOverlay) {
            sub += " · return inside, transits " + whenZ + " (blue) outside";
            if (m_transit.jdUt < m_retJd || m_transit.jdUt >= m_retNextJd) sub += " · outside this return's year";
        }
        m_centerSub->setText(sub);
        std::vector<IndianChartWidget::CenterLine> center = {
            { who, IndianChartWidget::CenterLine::Title },
            { name, IndianChartWidget::CenterLine::Caption },
            { returnStamp(m_retJd), IndianChartWidget::CenterLine::Text },
            { "Asc " + formatLonShort(rAscSid) + (solar ? " · Muntha " + signShort(muntha) + " H" + QString::number((muntha - rAsc + 12) % 12 + 1) : QString()),
              IndianChartWidget::CenterLine::Text },
            { QStringLiteral("age %1 · until %2").arg(age).arg(datefmt::jd(m_retNextJd, profileOffsetAt(m_retNextJd), false)),
              IndianChartWidget::CenterLine::Footer },
        };
        m_indian->setData(rAsc, "Asc", items, center);
        return;
    }

    if (m == Gochara) {
        fillGochara();
        return;
    }

    if (m == Dasha) {
        m_centerTitle->setText("Vimshottari");
        const double balance = (1.0 - moonNak.fraction) * vimshottariYears(moonNak.lord);
        m_centerSub->setText(QStringLiteral("Moon %1 %2 · balance at birth %3 %4 · running periods highlighted")
                                 .arg(nakshatraName(moonNak.index)).arg(moonNak.pada)
                                 .arg(bodyShort(moonNak.lord), yearsMonths(balance)));
        fillDashaTree();
        return;
    }

    const bool nak = m_chkNak->isChecked();
    const bool deg = m_chkDeg->isChecked();
    auto itemsFor = [&](const Chart& ch, bool transit, int div) {
        std::vector<IndianChartWidget::Item> items;
        for (const BodyPos& b : ch.bodies) {
            if (!outer && isOuter(b.body)) continue;
            const double sid = ch.siderealLon(b.lon);
            IndianChartWidget::Item it;
            it.abbr = bodyShort(b.body);
            it.sign = vargaSign(sid, div);
            it.retro = b.retro() && !isNode(b.body);
            it.transit = transit;
            it.id = static_cast<int>(b.body);
            it.card = transit ? transitCard(it.id) : div != 1 ? vargaCard(it.id, div) : natalCard(it.id);
            const Dignity dg = div == 1 ? dignityOf(b.body, sid) : signDignity(b.body, it.sign);
            if (!transit && dg != Dignity::None) {
                it.tag = dignityShort(dg);
                it.tagBad = dg == Dignity::Debilitated;
            }
            if (div == 1) {
                if (deg) it.deg = formatDeg(std::fmod(sid, 30.0));
                if (nak) {
                    NakshatraInfo n = nakshatraOf(sid);
                    it.note = nakshatraShort(n.index) + QString::number(n.pada);
                }
            }
            items.push_back(it);
        }
        return items;
    };
    using CL = IndianChartWidget::CenterLine;
    const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);

    if (m == Lunations) {
        const bool over = m_trOver->isChecked();
        auto items = itemsFor(m_transit, true, 1);
        if (over) {
            auto natal = itemsFor(c, false, 1);
            items.insert(items.begin(), natal.begin(), natal.end());
        }
        m_indian->setSplit(over);
        const double moonL = m_transit.siderealLon(m_transit.get(Body::Moon).lon);
        const int moonSign = static_cast<int>(moonL / 30.0);
        const QString name = lunationName(m_lun);
        const QString stamp = returnStamp(m_lun.jdUt);
        const QString pos = "Moon " + formatLonShort(moonL) + " · H" + QString::number((moonSign - ascSign + 12) % 12 + 1);
        m_centerTitle->setText(name + (over ? " over natal" : ""));
        m_centerSub->setText(stamp + " · " + pos + (over ? " · natal inside, lunation (blue) outside" : " · houses from natal Asc"));
        const NakshatraInfo n = nakshatraOf(moonL);
        m_indian->setData(ascSign, over ? "Asc" : "Natal Asc", items,
                          { { who, CL::Title }, { name, CL::Caption }, { datefmt::jd(m_lun.jdUt, profileOffsetAt(m_lun.jdUt), true), CL::Text },
                            { pos, CL::Text },
                            { nakshatraName(n.index) + " " + QString::number(n.pada) + " · " + bodyShort(n.lord), CL::Footer } });
        return;
    }

    if (m == Transits) {
        QStringList retro;
        for (const BodyPos& b : m_transit.bodies)
            if (b.retro() && !isNode(b.body) && (outer || !isOuter(b.body))) retro << bodyShort(b.body) + " R";
        const bool over = m_trOver->isChecked();
        auto items = itemsFor(m_transit, true, 1);
        if (over) {
            auto natal = itemsFor(c, false, 1);
            items.insert(items.begin(), natal.begin(), natal.end());
        }
        m_indian->setSplit(over);
        m_centerTitle->setText(over ? "Transit over natal" : "Transit (gochara)");
        m_centerSub->setText(when + (over ? " · natal inside, transit (blue) outside" : " · houses from natal Asc"));
        m_indian->setData(ascSign, over ? "Asc" : "Natal Asc", items,
                          { { who, CL::Title }, { over ? "Transit over natal" : "Transit", CL::Caption }, { when, CL::Text },
                            { over ? QStringLiteral("natal inside · transit outside") : "houses from natal Asc " + signShort(ascSign), CL::Text },
                            { retro.isEmpty() ? QStringLiteral("no retrogrades") : retro.join(" · "), CL::Footer } });
        return;
    }

    if (m_varga == MoonChart) {
        const int moonSign = static_cast<int>(moonSid / 30.0);
        m_centerTitle->setText("Chandra lagna");
        m_centerSub->setText("houses counted from the Moon · " + born + " " + place);
        m_indian->setData(moonSign, "Moon lagna", itemsFor(c, false, 1),
                          { { who, CL::Title }, { "Chandra lagna", CL::Caption },
                            { "Moon " + formatLonShort(moonSid) + " · " + nakshatraName(moonNak.index) + " " + QString::number(moonNak.pada), CL::Text },
                            { "1st house = " + signName(moonSign) + " · lord " + bodyShort(signLord(moonSign)), CL::Text } });
        return;
    }

    if (m_varga != D1) {
        static const int kDiv[] = { 1, 3, 7, 9, 10, 12 };
        static const char* kName[] = { "D1 Rashi", "D3 Drekkana", "D7 Saptamsa", "D9 Navamsa", "D10 Dasamsa", "D12 Dwadasamsa" };
        const int div = kDiv[m_varga];
        const double ascSid = c.siderealLon(c.asc);
        const int ascV = vargaSign(ascSid, div);
        // planets in the same sign as in D1 (in D9: vargottama)
        QStringList same;
        if (vargaSign(ascSid, div) == ascSign) same << "Asc";
        for (const BodyPos& b : c.bodies) {
            if (!outer && isOuter(b.body)) continue;
            const double sid = c.siderealLon(b.lon);
            if (vargaSign(sid, div) == static_cast<int>(sid / 30.0)) same << bodyShort(b.body);
        }
        const QString label = div == 9 ? QStringLiteral("vargottama") : QStringLiteral("same sign as D1");
        const QString vt = same.isEmpty() ? (div == 9 ? QStringLiteral("no vargottama") : QStringLiteral("nothing in its D1 sign"))
                                          : label + ": " + same.join(' ');
        const QString name = QString::fromLatin1(kName[m_varga]);
        m_centerTitle->setText(name);
        m_centerSub->setText("Asc " + signShort(ascV) + " · " + vt);
        m_indian->setData(ascV, "Asc", itemsFor(c, false, div),
                          { { who, CL::Title }, { name.section(' ', 1) + " · " + name.section(' ', 0, 0), CL::Caption },
                            { "Asc " + signName(ascV) + " · lord " + bodyShort(signLord(ascV)), CL::Text }, { vt, CL::Text } });
        return;
    }

    // D1
    const double ascSid = c.siderealLon(c.asc);
    const NakshatraInfo ascNak = nakshatraOf(ascSid);
    QString footer;
    if (m_mdNow >= 0 && m_adNow >= 0) {
        footer = bodyShort(m_dashas[m_mdNow].lord) + " / " + bodyShort(m_dashas[m_mdNow].sub[m_adNow].lord);
        double end = m_dashas[m_mdNow].sub[m_adNow].endJd;
        if (m_pdNow >= 0) {
            footer += " / " + bodyShort(m_pds[m_pdNow].lord);
            end = m_pds[m_pdNow].endJd;
        }
        footer += QString::fromUtf8(" → ") + datefmt::jd(end, profileOffsetAt(end), false);
    }
    m_centerTitle->setText("D1 Rashi");
    m_centerSub->setText(born + " " + place);
    std::vector<CL> center = {
        { who, CL::Title },
        { "Rashi · D1", CL::Caption },
        { datefmt::dateTime(p.localTime) + " " + geo::formatOffset(p.utcOffset) + (place.isEmpty() ? QString() : " · " + place), CL::Text },
        { "Asc " + formatLonShort(ascSid) + " · " + nakshatraName(ascNak.index) + " " + QString::number(ascNak.pada), CL::Text },
        { "Moon " + nakshatraName(moonNak.index) + " " + QString::number(moonNak.pada) + " · " + bodyShort(moonNak.lord), CL::Text },
    };
    if (!footer.isEmpty()) center.push_back({ footer, CL::Footer });
    m_indian->setData(ascSign, "Asc " + formatDeg(std::fmod(ascSid, 30.0)), itemsFor(c, false, 1), center);
}

void MainWindow::fillPositions()
{
    if (vedicTransitView()) {
        fillTransitPositions();
        return;
    }
    const Chart& c = shownChart();
    const bool outer = includeOuter();
    const auto& col = theme::colors();
    QTableWidget* t = m_posTable;
    t->clearContents();

    if (m_sidereal) {
        t->setColumnCount(9);
        t->setHorizontalHeaderLabels({ "PL", "LONG", "NAKSHATRA", "P", "NL", "H", "D9", "DIG", "SPEED" });
        for (int k = 0; k < 3; ++k) t->horizontalHeaderItem(k)->setToolTip({});   // left over from the Transits view
        t->horizontalHeaderItem(3)->setToolTip("Pada (quarter of the nakshatra)");
        t->horizontalHeaderItem(4)->setToolTip("Nakshatra lord");
        t->horizontalHeaderItem(5)->setToolTip("House");
        t->horizontalHeaderItem(6)->setToolTip("Navamsa sign");
        t->horizontalHeaderItem(7)->setToolTip("Dignity: Ex exalted, MT moolatrikona, Own own sign, Deb debilitated");
        t->horizontalHeaderItem(8)->setToolTip("Speed in degrees per day; R = retrograde");
    } else {
        t->setColumnCount(4);
        t->setHorizontalHeaderLabels({ "PL", "POSITION", "H", "SPEED" });
        t->horizontalHeaderItem(2)->setToolTip("House");
        t->horizontalHeaderItem(3)->setToolTip("Speed in degrees per day; R = retrograde");
    }

    std::vector<const BodyPos*> bodies;
    for (const BodyPos& b : c.bodies)
        if (outer || !isOuter(b.body)) bodies.push_back(&b);
    t->setRowCount(static_cast<int>(bodies.size()) + (m_sidereal ? 1 : 2));

    int row = 0;
    auto vedicRow = [&](int id, const QString& ab, double lon, const QString& house, const QString& speed, const QString& tip, bool accent) {
        const double sid = c.siderealLon(lon);
        const NakshatraInfo n = nakshatraOf(sid);
        const int sign = static_cast<int>(sid / 30.0);
        const QString deg = formatDeg(sid - sign * 30.0);
        t->setItem(row, 0, cell(ab, false, accent ? col.accent : col.text, true));
        t->setItem(row, 1, cell(signShort(sign) + (deg.size() < 6 ? "  " : " ") + deg, true));
        t->setItem(row, 2, cell(compactNakshatra(nakshatraName(n.index))));
        t->setItem(row, 3, cell(QString::number(n.pada), true));
        t->setItem(row, 4, cell(bodyShort(n.lord), false, col.dim));
        t->setItem(row, 5, cell(house, true));
        t->setItem(row, 6, cell(signShort(navamsaSign(sid)), false, col.dim));
        const Dignity dg = id < kAsc ? dignityOf(static_cast<Body>(id), sid) : Dignity::None;
        t->setItem(row, 7, cell(dignityShort(dg), false, dg == Dignity::Debilitated ? col.bad : col.good, true));
        t->setItem(row, 8, cell(speed, true, col.dim));
        for (int k = 0; k < 9; ++k) t->item(row, k)->setToolTip(tip + (dg != Dignity::None ? " · " + dignityName(dg) : QString()));
        t->item(row, 0)->setData(Qt::UserRole, id);
        ++row;
    };

    if (m_sidereal) {
        vedicRow(kAsc, "Asc", c.asc, "1", {}, QStringLiteral("Ascendant %1°").arg(c.siderealLon(c.asc), 0, 'f', 4), true);
        for (const BodyPos* b : bodies)
            vedicRow(static_cast<int>(b->body), bodyShort(b->body), b->lon, QString::number(c.houseOf(b->lon)),
                     speedText(b->speed, b->retro() && !isNode(b->body)),
                     QStringLiteral("%1 %2°").arg(bodyName(b->body)).arg(b->lon, 0, 'f', 4), false);
    } else {
        auto westRow = [&](int id, const QString& label, double lon, const QString& house, const QString& speed, const QString& tip, bool accent) {
            auto* name = cell(label, false, accent ? col.accent : col.text, true);
            t->setItem(row, 0, name);
            t->setItem(row, 1, cell(formatLonShort(lon), true));
            t->setItem(row, 2, cell(house, true));
            t->setItem(row, 3, cell(speed, true, col.dim));
            for (int k = 0; k < 4; ++k) t->item(row, k)->setToolTip(tip);
            t->item(row, 0)->setData(Qt::UserRole, id);
            ++row;
        };
        for (const BodyPos* b : bodies)
            westRow(static_cast<int>(b->body), bodyGlyph(b->body) + QChar(0xFE0E) + " " + shortName(b->body, true), b->lon, QString::number(c.houseOf(b->lon)),
                    speedText(b->speed, b->retro() && !isNode(b->body)),
                    QStringLiteral("%1 %2°").arg(bodyName(b->body)).arg(b->lon, 0, 'f', 4), false);
        westRow(kAsc, "As", c.asc, "1", {}, QStringLiteral("Ascendant %1°").arg(c.asc, 0, 'f', 4), true);
        westRow(kMc, "Mc", c.mc, QString::number(c.houseOf(c.mc)), {}, QStringLiteral("Midheaven %1°").arg(c.mc, 0, 'f', 4), true);
    }
    if (m_sidereal) fitColumns(t, { 2 });
    else fitColumns(t, { 1 });
    fitHeight(t);
}

void MainWindow::fillDashaPanel()
{
    const auto& col = theme::colors();
    auto off = [this](double jd) { return profileOffsetAt(jd); };   // DST rules of the chart's zone
    const double ref = m_transit.jdUt;

    // current chain with progress
    m_dashaNow->setRowCount(3);
    m_dashaNow->clearContents();
    struct L { const char* lvl; const DashaPeriod* p; };
    const L chain[3] = {
        { "MD", m_mdNow >= 0 ? &m_dashas[m_mdNow] : nullptr },
        { "AD", m_adNow >= 0 ? &m_dashas[m_mdNow].sub[m_adNow] : nullptr },
        { "PD", m_pdNow >= 0 ? &m_pds[m_pdNow] : nullptr },
    };
    for (int r = 0; r < 3; ++r) {
        m_dashaNow->setItem(r, 0, cell(chain[r].lvl, false, col.faint, true));
        if (!chain[r].p) {
            m_dashaNow->setItem(r, 1, cell(QString::fromUtf8("—")));
            continue;
        }
        const DashaPeriod& d = *chain[r].p;
        const double pct = (ref - d.startJd) / (d.endJd - d.startJd) * 100.0;
        m_dashaNow->setItem(r, 1, cell(bodyShort(d.lord), false, col.accent, true));
        m_dashaNow->setItem(r, 2, cell(datefmt::jd(d.startJd, off(d.startJd), false, datefmt::Width::Compact), true));
        m_dashaNow->setItem(r, 3, cell(datefmt::jd(d.endJd, off(d.endJd), false, datefmt::Width::Compact), true));
        m_dashaNow->setItem(r, 4, cell(QString::number(pct, 'f', 0) + "%", true, col.dim));
        for (int k = 0; k < 5; ++k)
            m_dashaNow->item(r, k)->setToolTip(QStringLiteral("%1 %2 · %3 → %4 · %5")
                                                   .arg(QString::fromLatin1(chain[r].lvl), bodyName(d.lord))
                                                   .arg(datefmt::jd(d.startJd, off(d.startJd), false), datefmt::jd(d.endJd, off(d.endJd), false),
                                                        yearsMonths((d.endJd - d.startJd) / 365.25)));
    }
    fitColumns(m_dashaNow, { 2, 3 });
    fitHeight(m_dashaNow);

    // three columns: mahadashas, antardashas of the running MD, pratyantars of the running AD
    m_dashaCols->setRowCount(9);
    m_dashaCols->clearContents();
    const QString md = m_mdNow >= 0 ? bodyShort(m_dashas[m_mdNow].lord) : QString();
    const QString ad = m_adNow >= 0 ? bodyShort(m_dashas[m_mdNow].sub[m_adNow].lord) : QString();
    m_dashaCols->setHorizontalHeaderLabels({ "MAHA", "ENDS", (md + " ANTAR").trimmed(), "ENDS",
                                             (ad + " PRATYANTAR").trimmed(), "ENDS" });
    // withDay: full date (pratyantars are short); otherwise month and year
    auto fillCol = [&](int c0, const std::vector<DashaPeriod>& list, int cur, bool withDay) {
        for (int r = 0; r < static_cast<int>(list.size()) && r < 9; ++r) {
            const bool on = r == cur;
            auto* l = cell(bodyShort(list[r].lord), false, on ? col.accent : col.text, true);
            const QString end = withDay ? datefmt::jd(list[r].endJd, off(list[r].endJd), false, datefmt::Width::Compact)
                                        : datefmt::jdMonthYear(list[r].endJd, off(list[r].endJd), datefmt::Width::Compact);
            auto* e = cell(end, true, on ? col.text : col.dim);
            if (on) {
                l->setBackground(col.accentBg);
                e->setBackground(col.accentBg);
            }
            const QString tip = QStringLiteral("%1 · %2 → %3").arg(bodyName(list[r].lord),
                                                                  datefmt::jd(list[r].startJd, off(list[r].startJd), false), datefmt::jd(list[r].endJd, off(list[r].endJd), false));
            l->setToolTip(tip);
            e->setToolTip(tip);
            m_dashaCols->setItem(r, c0, l);
            m_dashaCols->setItem(r, c0 + 1, e);
        }
    };
    fillCol(0, m_dashas, m_mdNow, false);
    if (m_mdNow >= 0) fillCol(2, m_dashas[m_mdNow].sub, m_adNow, false);
    if (m_adNow >= 0) fillCol(4, m_pds, m_pdNow, true);
    // the pratyantar column shows full dates; let it take the spare width
    fitColumns(m_dashaCols, { 5 });
}

void MainWindow::fillTransitTables()
{
    const bool outer = includeOuter();
    const auto& col = theme::colors();
    const Chart& tr = m_transit;

    // Vedic: positions with house counted from the natal ascendant sign
    const int ascSign = static_cast<int>(m_natal.siderealLon(m_natal.asc) / 30.0);
    QTableWidget* v = m_vTransitTable;
    v->clearContents();
    v->setRowCount(0);
    for (const BodyPos& b : tr.bodies) {
        if (!outer && isOuter(b.body)) continue;
        const double sid = tr.siderealLon(b.lon);
        const NakshatraInfo n = nakshatraOf(sid);
        int r = v->rowCount();
        v->insertRow(r);
        v->setItem(r, 0, cell(bodyShort(b.body), false, col.transit, true));
        v->item(r, 0)->setData(Qt::UserRole, static_cast<int>(b.body));
        v->setItem(r, 1, cell(formatLonShort(sid), true));
        v->setItem(r, 2, cell(compactNakshatra(nakshatraName(n.index)) + " " + QString::number(n.pada)));
        v->setItem(r, 3, cell(QString::number((static_cast<int>(sid / 30.0) - ascSign + 12) % 12 + 1), true));
        v->setItem(r, 4, cell(speedText(b.speed, b.retro() && !isNode(b.body)), true, col.dim));
    }
    fitColumns(v, { 2 });

    // Western: positions plus aspects to natal points within the orb
    // the aspects follow the gear on the wheel: to natal (natal names) and / or to transits ("tr" names)
    const bool tn = m_actLinesTN->isChecked(), tt = m_actLinesTT->isChecked();
    const auto asp = tn ? transitAspects(tr, m_natal, outer, outerOrb()) : std::vector<Aspect> {};
    const auto angAsp = tn ? angleAspects(tr, m_natal.asc, m_natal.mc, outer, 1.0, outerOrb()) : std::vector<AngleAspect> {};
    const auto ttAsp = tt ? natalAspects(tr, outer, 1.0, outerOrb()) : std::vector<Aspect> {};
    QTableWidget* w = m_wTransitTable;
    w->clearContents();
    w->setRowCount(0);
    const QString OW = outerWord().toUpper();
    w->horizontalHeaderItem(4)->setText((tn && tt ? QStringLiteral("TO NATAL + ") + OW : tt ? QStringLiteral("TO ") + OW : QStringLiteral("TO NATAL"))
                                        + QStringLiteral(" (≤%1°)").arg(outerOrb(), 0, 'f', 1));
    for (const BodyPos& b : tr.bodies) {
        if (!outer && isOuter(b.body)) continue;
        QStringList hits;
        for (const Aspect& a : asp)
            if (a.a == b.body)
                hits << aspectShort(a.def->type) + " " + shortName(a.b, true) + " " + formatDeg(a.orb) + (a.applying ? "a" : "s");
        for (const AngleAspect& a : angAsp)
            if (a.body == b.body) hits << aspectShort(a.def->type) + (a.mc ? " Mc " : " As ") + formatDeg(a.orb) + (a.applying ? "a" : "s");
        for (const Aspect& a : ttAsp)
            if (a.a == b.body || a.b == b.body)
                hits << aspectShort(a.def->type) + " " + outerAbbr() + " " + shortName(a.a == b.body ? a.b : a.a, true) + " " + formatDeg(a.orb) + (a.applying ? "a" : "s");
        int r = w->rowCount();
        w->insertRow(r);
        w->setItem(r, 0, cell(bodyGlyph(b.body) + QChar(0xFE0E) + " " + shortName(b.body, true), false, col.transit, true));
        w->item(r, 0)->setData(Qt::UserRole, static_cast<int>(b.body));
        w->setItem(r, 1, cell(formatLonShort(b.lon), true));
        w->setItem(r, 2, cell(QString::number(m_natal.houseOf(b.lon)), true));
        w->setItem(r, 3, cell(speedText(b.speed, b.retro() && !isNode(b.body)), true, col.dim));
        auto* h = cell(hits.isEmpty() ? QString::fromUtf8("—") : hits.join(" · "), true);
        h->setToolTip(hits.join("\n"));
        w->setItem(r, 4, h);
    }
    fitColumns(w, { 4 });
}

void MainWindow::fillAspects()
{
    // one list for planet-planet aspects and planet-angle aspects (ids: body, kAsc, kMc)
    struct Row { int a, b; const AspectDef* def; double orb; bool applying; };
    std::vector<Row> rows;
    const bool majorOnly = m_chkMajorOnly->isChecked();
    auto keep = [majorOnly](const AspectDef* d) { return !majorOnly || d->type != AspectType::Quincunx; };
    // Western Transits: what the gear on the wheel selects (transit ids are 100 + body)
    // Returns with an overlay: the overlay (natal or transits) to the return chart, as on the wheel
    const bool retOv = !m_sidereal && mode() == Returns && m_retChartJd > 0 && retOverlay() != OvNone;
    const bool trView = !m_sidereal && (outerMode(mode()) || retOv);
    const Chart& oc = retOv && retOverlay() == OvNatal ? m_natal : m_transit;   // outer ring
    const Chart& ic = retOv ? m_return : m_natal;                                 // inner chart
    const QString ow = retOv ? (retOverlay() == OvNatal ? QStringLiteral("natal") : QStringLiteral("transit")) : outerWord();
    const QString iw = retOv ? QStringLiteral("return") : QStringLiteral("natal");
    if (trView) {
        const double orb = outerOrb();
        if (retOv || m_actLinesTN->isChecked()) {
            for (const Aspect& a : transitAspects(oc, ic, includeOuter(), orb))
                if (keep(a.def)) rows.push_back({ 100 + static_cast<int>(a.a), static_cast<int>(a.b), a.def, a.orb, a.applying });
            for (const AngleAspect& a : angleAspects(oc, ic.asc, ic.mc, includeOuter(), 1.0, orb))
                if (keep(a.def)) rows.push_back({ 100 + static_cast<int>(a.body), a.mc ? kMc : kAsc, a.def, a.orb, a.applying });
        }
        if (!retOv && m_actLinesTT->isChecked())
            for (const Aspect& a : natalAspects(oc, includeOuter(), 1.0, orb))
                if (keep(a.def)) rows.push_back({ 100 + static_cast<int>(a.a), 100 + static_cast<int>(a.b), a.def, a.orb, a.applying });
    } else {
        const Chart& chart = shownChart();
        for (const Aspect& a : natalAspects(chart, includeOuter(), natalOrbScale()))
            if (keep(a.def)) rows.push_back({ static_cast<int>(a.a), static_cast<int>(a.b), a.def, a.orb, a.applying });
        for (const AngleAspect& a : angleAspects(chart, chart.asc, chart.mc, includeOuter(), natalOrbScale()))
            if (keep(a.def)) rows.push_back({ static_cast<int>(a.body), a.mc ? kMc : kAsc, a.def, a.orb, a.applying });
    }
    const int sel = m_wheelFocus ? (m_selOuter ? 100 + m_sel : m_sel) : -1;
    auto involves = [sel](const Row& a) { return sel >= 0 && (a.a == sel || a.b == sel); };
    std::stable_sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b) {
        if (involves(a) != involves(b)) return involves(a);
        return a.orb < b.orb;
    });
    // planets with their glyph, like the positions table
    auto shortOf = [](int id) {
        if (id == kAsc) return QStringLiteral("As");
        if (id == kMc) return QStringLiteral("Mc");
        const Body b = static_cast<Body>(id % 100);
        return bodyGlyph(b) + QChar(0xFE0E) + " " + shortName(b, true);
    };
    auto nameOf = [trView, ow, iw](int id) {
        const QString n = id == kAsc ? QStringLiteral("Ascendant") : id == kMc ? QStringLiteral("Midheaven") : bodyName(static_cast<Body>(id % 100));
        if (!trView) return n;
        return (id >= 100 ? ow : iw) + " " + n;
    };
    QTableWidget* t = m_aspTable;
    t->horizontalHeaderItem(0)->setText(trView ? ow.toUpper() : QStringLiteral("P1"));
    t->horizontalHeaderItem(2)->setText(trView ? QStringLiteral("TO") : QStringLiteral("P2"));
    t->clearContents();
    t->setRowCount(static_cast<int>(rows.size()));
    for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
        const Row& a = rows[r];
        const bool angle = a.b == kAsc || a.b == kMc;
        const QColor tCol = theme::colors().transit;
        t->setItem(r, 0, cell(shortOf(a.a), false, a.a >= 100 ? tCol : QColor(), true));
        t->item(r, 0)->setData(Qt::UserRole, a.a);
        // aspect glyph + abbreviation in the aspect's own colour (the same as its line in the wheel)
        auto* ac = cell(QString::fromUtf16(a.def->glyph) + QChar(0xFE0E) + " " + aspectShort(a.def->type), false,
                        aspectColor(a.def->type), true);
        // the UI font has no aspect glyphs; Segoe UI Symbol draws them full size (and has the letters too)
        QFont gf = ac->font();
        gf.setFamilies({ QStringLiteral("Segoe UI Symbol"), gf.family() });
        ac->setFont(gf);
        t->setItem(r, 1, ac);
        // in Transits the second point says which chart it belongs to: natal, or transit (blue, dashed line)
        const QString p2 = shortOf(a.b) + (trView ? "  " + (a.b >= 100 ? ow : iw) : QString());
        t->setItem(r, 2, cell(p2, false, a.b >= 100 ? tCol : angle ? theme::colors().accent : QColor(), true));
        t->item(r, 2)->setData(Qt::UserRole, a.b);
        t->setItem(r, 3, cell(formatDeg(a.orb), true, theme::colors().dim));
        t->setItem(r, 4, cell(a.applying ? "A" : "S", true));
        QString tip = QStringLiteral("%1 %2 %3 · orb %4 · %5").arg(nameOf(a.a), QString::fromLatin1(a.def->name), nameOf(a.b),
                                                                  formatDeg(a.orb), a.applying ? "applying" : "separating");
        if (angle && a.def->type == AspectType::Opposition)
            tip += a.b == kAsc ? QStringLiteral(" (conjunct the Descendant)") : QStringLiteral(" (conjunct the IC)");
        for (int k = 0; k < 5; ++k) {
            t->item(r, k)->setToolTip(tip);
            if (involves(a)) t->item(r, k)->setBackground(theme::colors().accentBg);
        }
    }
    fitColumns(t, { 3 });

    // totals of what the table lists (follows the major-only filter and the chart shown),
    // shown in the wheel's bottom-right corner
    int pos = 0, neg = 0, neu = 0;
    for (const Row& a : rows) {
        switch (a.def->type) {
        case AspectType::Trine:
        case AspectType::Sextile: ++pos; break;
        case AspectType::Square:
        case AspectType::Opposition: ++neg; break;
        default: ++neu; break;
        }
    }
    WheelWidget::AspectTotals tot;
    if (!m_sidereal) {
        QStringList what;
        if (trView) {
            if (retOv || m_actLinesTN->isChecked()) what << ow + QString::fromUtf8(" → ") + iw;
            if (!retOv && m_actLinesTT->isChecked()) what << ow + QString::fromUtf8(" → ") + ow;
        } else {
            what << (mode() == Returns && m_retChartJd > 0 ? QStringLiteral("return chart") : QStringLiteral("natal chart"));
        }
        tot.title = (what.isEmpty() ? QStringLiteral("no lines selected") : what.join(" + "))
                    + (majorOnly ? QStringLiteral(" · major") : QString());
        tot.pos = pos;
        tot.neg = neg;
        tot.neu = neu;
    }
    m_wheel->setAspectTotals(tot);
}

void MainWindow::fillCusps()
{
    QTableWidget* t = m_cuspTable;
    t->clearContents();
    t->setRowCount(6);
    for (int r = 0; r < 6; ++r) {
        t->setItem(r, 0, cell(QString::number(r + 1), true, {}, true));
        t->setItem(r, 1, cell(formatLonShort(m_natal.cusps[r]), true));
        t->setItem(r, 2, cell(QString::number(r + 7), true, {}, true));
        t->setItem(r, 3, cell(formatLonShort(m_natal.cusps[r + 6]), true));
    }
    fitColumns(t, { 1, 3 });
}

void MainWindow::fillDashaTree()
{
    const auto& col = theme::colors();
    auto off = [this](double jd) { return profileOffsetAt(jd); };   // DST rules of the chart's zone
    const double ref = m_transit.jdUt;
    m_dashaTree->clear();
    m_dashaTimeline->setData(m_dashas, ref, off);
    QTreeWidgetItem* scrollTo = nullptr;

    auto make = [&](const QString& label, const DashaPeriod& d, bool current) {
        auto* it = new QTreeWidgetItem({ label, datefmt::jd(d.startJd, off(d.startJd), false), datefmt::jd(d.endJd, off(d.endJd), false),
                                         yearsMonths((d.endJd - d.startJd) / 365.25) });
        for (int c = 1; c < 4; ++c) it->setFont(c, theme::monoFont(12));
        if (current) {
            for (int c = 0; c < 4; ++c) {
                QFont f = c == 0 ? theme::uiFont(12, true) : theme::monoFont(12, true);
                it->setFont(c, f);
                it->setBackground(c, col.accentBg);
            }
            it->setForeground(0, col.accent);
        }
        return it;
    };

    for (const DashaPeriod& md : m_dashas) {
        const bool mdCur = ref >= md.startJd && ref < md.endJd;
        auto* top = make(bodyName(md.lord) + " Mahadasha", md, mdCur);
        for (const DashaPeriod& ad : md.sub) {
            const bool adCur = ref >= ad.startJd && ref < ad.endJd;
            auto* child = make(bodyShort(md.lord) + " / " + bodyShort(ad.lord), ad, adCur);
            for (const DashaPeriod& pd : vimshottariSub(ad)) {
                const bool pdCur = ref >= pd.startJd && ref < pd.endJd;
                auto* g = make(bodyShort(md.lord) + " / " + bodyShort(ad.lord) + " / " + bodyShort(pd.lord), pd, pdCur);
                child->addChild(g);
                if (pdCur) scrollTo = g;
            }
            top->addChild(child);
            if (adCur) child->setExpanded(true);
        }
        m_dashaTree->addTopLevelItem(top);
        if (mdCur) top->setExpanded(true);
    }
    for (int c = 0; c < 4; ++c) m_dashaTree->resizeColumnToContents(c);
    m_dashaTree->setColumnWidth(0, m_dashaTree->columnWidth(0) + 40);
    // date columns: wide enough for the longest date in the current style (bold rows included)
    const QFontMetrics fm(theme::monoFont(12, true));
    const int dateW = fm.horizontalAdvance(datefmt::date(2026, 9, 28)) + 24;
    for (int c = 1; c < 3; ++c) m_dashaTree->setColumnWidth(c, std::max(m_dashaTree->columnWidth(c), dateW));
    if (scrollTo) m_dashaTree->scrollToItem(scrollTo, QAbstractItemView::PositionAtCenter);
}

void MainWindow::fillStatus()
{
    const Settings s = m_natal.settings;
    QString node = s.trueNode ? QStringLiteral("true node") : QStringLiteral("mean node");
    if (m_sidereal)
        m_stCalc->setText(QStringLiteral("Sidereal · %1 %2 · %3 · %4")
                              .arg(m_ayanamsa->currentText(), dms(m_natal.ayanamsa), m_houses->currentText(), node));
    else
        m_stCalc->setText(QStringLiteral("Tropical · %1 · %2").arg(m_houses->currentText(), node));
    m_stJd->setText(QStringLiteral("JD %1").arg(m_natal.jdUt, 0, 'f', 4));
}

// ---------------------------------------------------------------------------

void MainWindow::copyPositions()
{
    QStringList lines;
    QStringList head;
    for (int c = 0; c < m_posTable->columnCount(); ++c) head << m_posTable->horizontalHeaderItem(c)->text();
    lines << head.join('\t');
    for (int r = 0; r < m_posTable->rowCount(); ++r) {
        QStringList cells;
        for (int c = 0; c < m_posTable->columnCount(); ++c)
            cells << (m_posTable->item(r, c) ? m_posTable->item(r, c)->text() : QString());
        lines << cells.join('\t');
    }
    QApplication::clipboard()->setText(lines.join('\n'));
    statusBar()->showMessage("Positions copied to the clipboard", 2500);
}

void MainWindow::showShortcuts()
{
    const QList<QPair<QString, QString>> keys = {
        { "Ctrl+N / Ctrl+O", "New chart / open a saved chart" },
        { "Ctrl+E", "Edit chart data" },
        { "Ctrl+S / Ctrl+Shift+S", "Save / save as new chart" },
        { "Ctrl+W", "Close tab" },
        { "Ctrl+Tab, Alt+1…9", "Next tab, go to tab" },
        { "Ctrl+1 / Ctrl+2", "Sidereal (Vedic) / Tropical (Western)" },
        { "Ctrl+Alt+1…7", "Chart mode: 1 Natal, 2 Dasha, 3 Transits, 4 Progressions, 5 Returns, 6 Lunations, 7 Gochara (Vedic)" },
        { "Alt+Shift+1 / 2", "D1 / D9" },
        { "Alt+Left / Alt+Right", "Step transit time back / forward" },
        { "Alt+0", "Transit time = now" },
        { "Alt+PgUp / Alt+PgDown", "Previous / next solar or lunar return" },
        { "Alt+Home", "The return in effect now" },
        { "Ctrl+B / Ctrl+J", "Show or hide Controls / Info panel" },
        { "Ctrl+C", "Copy selected table rows" },
        { "Ctrl+Shift+C", "Copy all positions" },
    };
    QString html = "<table cellspacing=0 cellpadding=3>";
    for (const auto& k : keys)
        html += "<tr><td style='font-family:Consolas; padding-right:16px'>" + k.first.toHtmlEscaped() + "</td><td>"
              + k.second.toHtmlEscaped() + "</td></tr>";
    html += "</table>";
    QMessageBox::information(this, "Keyboard shortcuts", html);
}

// ---------------------------------------------------------------------------
// selection

void MainWindow::selectBody(int id)
{
    const bool outer = id >= 100;   // a planet of the wheel's outer ring
    if (outer) id -= 100;
    if (id < 0 || id > kMc || (outer && id >= kAsc)) return;
    m_sel = id;
    m_selOuter = outer;
    m_wheelFocus = true;
    refreshSelection();
}

void MainWindow::syncTableSelection(QTableWidget* t)
{
    for (int r = 0; r < t->rowCount(); ++r) {
        QTableWidgetItem* it = t->item(r, 0);
        if (it && it->data(Qt::UserRole).isValid() && it->data(Qt::UserRole).toInt() == m_sel) {
            if (t->currentRow() != r) t->setCurrentCell(r, 0);
            t->selectRow(r);
            return;
        }
    }
    t->clearSelection();
    t->setCurrentCell(-1, -1);
}

void MainWindow::refreshSelection()
{
    if (!hasOuterRing()) m_selOuter = false;
    m_syncSel = true;
    m_indian->setSelected(m_sel < kAsc ? (m_selOuter ? 100 + m_sel : m_sel) : -1);
    // the wheel also shows Asc / MC selected; outer-ring planets are 100 + body
    m_wheel->setSelected(m_wheelFocus && m_sel <= kMc ? (m_selOuter ? 100 + m_sel : m_sel) : -1);
    for (QTableWidget* t : { m_posTable, m_vTransitTable, m_wTransitTable, m_retTable, m_vedhaTable }) {
        const bool transitRows = t == m_vedhaTable || (t == m_posTable && vedicTransitView());
        if (transitRows && !m_selOuter) {   // a natal planet is selected: no transit row matches
            t->clearSelection();
            t->setCurrentCell(-1, -1);
        } else syncTableSelection(t);
    }
    m_indian->setMarks(drishtiMarks());
    fillAspects();
    fillHouses();
    fillEvents();
    fillSelCard();
    m_syncSel = false;
}

void MainWindow::fillSelCard()
{
    const CardData card = selectedCard();
    const bool body = m_sel < kAsc;
    if (m_sidereal || !body) {
        m_selGlyph->setFont(theme::uiFont(20, true));
        m_selGlyph->setText(m_sel == kAsc ? (m_sidereal ? "Asc" : "As")
                            : m_sel == kMc ? "Mc"
                                           : shortName(static_cast<Body>(m_sel), !m_sidereal));
    } else {
        QFont f("Segoe UI Symbol");
        f.setPixelSize(24);
        m_selGlyph->setFont(f);
        m_selGlyph->setText(bodyGlyph(static_cast<Body>(m_sel)) + QChar(0xFE0E));
    }
    m_selName->setText(card.title);
    m_selFull->setText(card.full);
    for (int i = 0; i < m_selKeys.size(); ++i) {
        const bool has = i < static_cast<int>(card.rows.size());
        m_selKeys[i]->setText(has ? card.rows[i].first : QString());
        m_selVals[i]->setText(has ? card.rows[i].second : QString());
        m_selVals[i]->setToolTip(has ? card.rows[i].second : QString());
    }
}

// Houses ruled by a body: whole-sign houses from the ascendant sign (Vedic),
// or the houses whose cusp sign it rules (Western). Classical rulers only.
QString MainWindow::housesRuled(int body) const
{
    QStringList out;
    const Chart& c = m_natal;
    if (m_sidereal) {
        const int asc = static_cast<int>(c.siderealLon(c.asc) / 30.0);
        for (int h = 0; h < 12; ++h)
            if (static_cast<int>(signLord((asc + h) % 12)) == body) out << "H" + QString::number(h + 1);
    } else {
        for (int h = 0; h < 12; ++h)
            if (static_cast<int>(signLord(static_cast<int>(c.cusps[h] / 30.0))) == body) out << "H" + QString::number(h + 1);
    }
    return out.isEmpty() ? QString::fromUtf8("—") : out.join(' ');
}

// Details of a natal point; used for hover cards and the selected-planet card.
// One card row per aspect to an angle ("Sqr Mo" | "0°50' sep"), so none get cut off.
static void addAngleAspectRows(CardData& card, const std::vector<AngleAspect>& list, bool mc)
{
    int n = 0;
    for (const AngleAspect& a : list) {
        if (a.mc != mc) continue;
        card.rows.push_back({ aspectShort(a.def->type) + " " + shortName(a.body, true),
                              formatDeg(a.orb) + (a.applying ? " applying" : " separating") });
        ++n;
    }
    if (n == 0) card.rows.push_back({ "Aspects", QString::fromUtf8("—") });
}

CardData MainWindow::natalCard(int id) const
{
    CardData card;
    const Chart& c = m_natal;
    const Chart& tr = m_transit;
    const QString dash = QString::fromUtf8("—");
    const QString degPerDay = QString::fromUtf8("°/d");
    const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    // Vedic: whole-sign count from the natal Asc; Western: natal cusps
    auto natalHouse = [&](double lon) {
        return m_sidereal ? (static_cast<int>(c.siderealLon(lon) / 30.0) - ascSign + 12) % 12 + 1 : c.houseOf(lon);
    };

    if (id == kAsc || id == kMc) {
        const double lon = id == kAsc ? c.asc : c.mc;
        const double sid = c.siderealLon(lon);
        const double shown = m_sidereal ? sid : lon;
        const int sign = static_cast<int>(shown / 30.0);
        const Body lord = signLord(sign);
        card.title = id == kAsc ? QStringLiteral("Ascendant") : QStringLiteral("Midheaven");
        card.full = formatLonShort(shown);
        card.rows.push_back({ "Long", QString::number(shown, 'f', 4) + QString::fromUtf8("°") });
        if (m_sidereal) {
            const NakshatraInfo n = nakshatraOf(sid);
            card.rows.push_back({ "Nakshatra", nakshatraName(n.index) + " " + QString::number(n.pada) + " · " + bodyShort(n.lord) });
            card.rows.push_back({ "D9", signName(navamsaSign(sid)) });
        }
        const BodyPos& lp = c.get(lord);
        card.rows.push_back({ "Ruler", bodyName(lord) + " · " + formatLonShort(m_sidereal ? c.siderealLon(lp.lon) : lp.lon)
                                           + " · H" + QString::number(natalHouse(lp.lon)) });
        if (id == kAsc) {
            QStringList in1;
            for (const BodyPos& b : c.bodies)
                if ((includeOuter() || !isOuter(b.body)) && natalHouse(b.lon) == 1) in1 << shortName(b.body, !m_sidereal);
            card.rows.push_back({ "In H1", in1.isEmpty() ? dash : in1.join(' ') });
        }
        if (!m_sidereal) addAngleAspectRows(card, angleAspects(c, c.asc, c.mc, includeOuter(), natalOrbScale()), id == kMc);
        return card;
    }

    const Body body = static_cast<Body>(id);
    const BodyPos& b = c.get(body);
    const BodyPos& t = tr.get(body);
    const bool r = b.retro() && !isNode(body);
    const bool tr_r = t.retro() && !isNode(body);
    const double sid = c.siderealLon(b.lon);
    const double shown = m_sidereal ? sid : b.lon;
    const int sign = static_cast<int>(shown / 30.0);
    const double tShown = m_sidereal ? tr.siderealLon(t.lon) : t.lon;
    card.title = bodyName(body);
    card.full = formatLonShort(shown) + (r ? " R" : "") + " · H" + QString::number(natalHouse(b.lon));
    card.rows.push_back({ "Long", QString::number(shown, 'f', 4) + QString::fromUtf8("°") });

    if (m_sidereal) {
        const NakshatraInfo n = nakshatraOf(sid);
        card.rows.push_back({ "Nakshatra", nakshatraName(n.index) + " " + QString::number(n.pada) + " · " + bodyShort(n.lord) });
        card.rows.push_back({ "House", QString::number(natalHouse(b.lon)) + " · " + signShort(sign) + " ld " + bodyShort(signLord(sign)) });
        card.rows.push_back({ "D9", signName(navamsaSign(sid)) });
        const Dignity dg = dignityOf(body, sid);
        card.rows.push_back({ "Dignity", dg == Dignity::None ? dash : dignityName(dg) });
        card.rows.push_back({ "Drishti", drishtiText(id) });
        card.rows.push_back({ "Speed", speedText(b.speed, false) + degPerDay + (r ? " R" : "") });
        card.rows.push_back({ "Rules", housesRuled(id) });
        card.rows.push_back({ mode() == Lunations ? QStringLiteral("Lunation") : QStringLiteral("Now"), formatLonShort(tShown) + (tr_r ? " R" : "") + " · H" + QString::number(natalHouse(t.lon)) });
        // running dasha periods ruled by this planet
        QStringList d;
        if (m_mdNow >= 0 && m_dashas[m_mdNow].lord == body) d << "MD";
        if (m_adNow >= 0 && m_dashas[m_mdNow].sub[m_adNow].lord == body) d << "AD";
        if (m_pdNow >= 0 && m_pds[m_pdNow].lord == body) d << "PD";
        card.rows.push_back({ "Dasha", d.isEmpty() ? dash : "running " + d.join(", ") });
    } else {
        QStringList asp;
        for (const Aspect& a : natalAspects(c, includeOuter(), natalOrbScale()))
            if (a.a == body || a.b == body)
                asp << aspectShort(a.def->type) + " " + shortName(a.a == body ? a.b : a.a, true) + " " + formatDeg(a.orb)
                           + (a.applying ? "a" : "s");
        for (const AngleAspect& a : angleAspects(c, c.asc, c.mc, includeOuter(), natalOrbScale()))
            if (a.body == body) asp << aspectShort(a.def->type) + (a.mc ? " Mc " : " As ") + formatDeg(a.orb) + (a.applying ? "a" : "s");
        QStringList hits;
        for (const Aspect& a : transitAspects(tr, c, includeOuter(), outerOrb()))
            if (a.b == body) hits << outerAbbr() + "." + shortName(a.a, true) + " " + aspectShort(a.def->type) + " " + formatDeg(a.orb);
        card.rows.push_back({ "House", QString::number(c.houseOf(b.lon)) });
        card.rows.push_back({ "Speed", speedText(b.speed, false) + degPerDay + (r ? " R" : "") });
        card.rows.push_back({ "Rules", housesRuled(id) });
        card.rows.push_back({ "Sign ruler", bodyName(signLord(sign)) });
        card.rows.push_back({ "Aspects", asp.isEmpty() ? dash : asp.join(" · ") });
        card.rows.push_back({ outerMode(mode()) && mode() != Transits ? QString(outerWord().left(1).toUpper() + outerWord().mid(1)) : QStringLiteral("Transit"), formatLonShort(t.lon) + (tr_r ? " R" : "") + " · H" + QString::number(c.houseOf(t.lon)) });
        card.rows.push_back({ "Hit by", hits.isEmpty() ? dash : hits.join(" · ") });
    }
    return card;
}

CardData MainWindow::transitCard(int id) const
{
    CardData card;
    const Body body = static_cast<Body>(id);
    const Chart& c = m_natal;
    const Chart& tr = m_transit;
    const QString dash = QString::fromUtf8("—");
    const BodyPos& t = tr.get(body);
    const bool r = t.retro() && !isNode(body);
    card.title = bodyName(body) + " (" + outerWord() + ")";
    if (m_sidereal) {
        const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
        const double sid = tr.siderealLon(t.lon);
        const int sign = static_cast<int>(sid / 30.0);
        const NakshatraInfo n = nakshatraOf(sid);
        QStringList natalIn;
        for (const BodyPos& b : c.bodies)
            if ((includeOuter() || !isOuter(b.body)) && static_cast<int>(c.siderealLon(b.lon) / 30.0) == sign)
                natalIn << bodyShort(b.body);
        const double natalMoonSid = c.siderealLon(c.get(Body::Moon).lon);
        const int moonSign = static_cast<int>(natalMoonSid / 30.0);
        const Dignity dg = dignityOf(body, sid);
        card.full = formatLonShort(sid) + (r ? " R" : "");
        card.rows.push_back({ "Nakshatra", nakshatraName(n.index) + " " + QString::number(n.pada) + " · " + bodyShort(n.lord) });
        card.rows.push_back({ "Houses", QStringLiteral("%1 from Asc · %2 from Mo").arg((sign - ascSign + 12) % 12 + 1).arg((sign - moonSign + 12) % 12 + 1) });
        if (mode() == Transits && !isOuter(body)) {
            for (const GocharaVedha& v : gocharaVedha(tr, moonSign)) {
                if (v.body != body) continue;
                QString g;
                if (!v.good) g = QStringLiteral("not a good house from Mo");
                else if (v.blocked()) {
                    QStringList by;
                    for (Body b : v.by) by << bodyShort(b);
                    g = QStringLiteral("good, blocked by ") + by.join(' ') + " in H" + QString::number(v.vedhaHouse);
                } else g = QStringLiteral("good, no vedha");
                card.rows.push_back({ "Gochara", g });
            }
            const int tara = taraOf(nakshatraOf(natalMoonSid).index, n.index);
            const int q = taraQuality(tara);
            card.rows.push_back({ "Tara", QStringLiteral("%1 (%2) · %3").arg(taraName(tara)).arg(tara)
                                              .arg(q > 0 ? QStringLiteral("good") : q < 0 ? QStringLiteral("bad") : QStringLiteral("janma, mixed")) });
        }
        card.rows.push_back({ "Dignity", dg == Dignity::None ? dash : dignityName(dg) });
        card.rows.push_back({ "Speed", speedText(t.speed, false) + QString::fromUtf8("°/d") + (r ? " R" : "") });
        card.rows.push_back({ "Natal in", natalIn.isEmpty() ? dash : natalIn.join(' ') });
        card.rows.push_back({ "Natal pos", formatLonShort(c.siderealLon(c.get(body).lon)) });
    } else {
        QStringList hits;
        for (const Aspect& a : transitAspects(tr, c, includeOuter(), outerOrb()))
            if (a.a == body)
                hits << aspectShort(a.def->type) + " " + shortName(a.b, true) + " " + formatDeg(a.orb) + (a.applying ? "a" : "s");
        for (const AngleAspect& a : angleAspects(tr, c.asc, c.mc, includeOuter(), 1.0, outerOrb()))
            if (a.body == body) hits << aspectShort(a.def->type) + (a.mc ? " Mc " : " As ") + formatDeg(a.orb) + (a.applying ? "a" : "s");
        card.full = formatLonShort(t.lon) + (r ? " R" : "");
        card.rows.push_back({ "Speed", speedText(t.speed, false) + QString::fromUtf8("°/d") + (r ? " R" : "") });
        card.rows.push_back({ "Natal H", QString::number(c.houseOf(t.lon)) });
        card.rows.push_back({ "To natal", hits.isEmpty() ? dash : hits.join(" · ") });
        card.rows.push_back({ "Natal pos", formatLonShort(c.get(body).lon) });
    }
    return card;
}

CardData MainWindow::vargaCard(int id, int div) const
{
    CardData card;
    const Body body = static_cast<Body>(id);
    const double sid = m_natal.siderealLon(m_natal.get(body).lon);
    const int d1 = static_cast<int>(sid / 30.0);
    const int dv = vargaSign(sid, div);
    const int ascV = vargaSign(m_natal.siderealLon(m_natal.asc), div);
    const QString dn = "D" + QString::number(div);
    const Dignity dg = signDignity(body, dv);
    card.title = bodyName(body);
    card.full = dn + " " + signShort(dv) + " · H" + QString::number((dv - ascV + 12) % 12 + 1);
    card.rows.push_back({ "D1", formatLonShort(sid) });
    card.rows.push_back({ dn, signName(dv) + " · ld " + bodyShort(signLord(dv)) });
    card.rows.push_back({ "Dignity", dg == Dignity::None ? QString::fromUtf8("—") : dignityName(dg) });
    card.rows.push_back({ div == 9 ? "Vargottama" : "Same as D1", d1 == dv ? QStringLiteral("yes") : QStringLiteral("no") });
    return card;
}

// Graha drishti of a natal planet: "H7 Ve · H10" (aspected houses from the ascendant, with occupants).
QString MainWindow::drishtiText(int id) const
{
    if (id >= kAsc) return {};
    const Chart& c = m_natal;
    const Body body = static_cast<Body>(id);
    const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    const int from = static_cast<int>(c.siderealLon(c.get(body).lon) / 30.0);
    QStringList parts;
    for (int off : drishtiOffsets(body)) {
        const int sign = (from + off - 1) % 12;
        QString s = "H" + QString::number((sign - ascSign + 12) % 12 + 1);
        for (const BodyPos& b : c.bodies)
            if (b.body != body && (includeOuter() || !isOuter(b.body)) && static_cast<int>(c.siderealLon(b.lon) / 30.0) == sign)
                s += " " + bodyShort(b.body);
        parts << s;
    }
    return parts.isEmpty() ? QStringLiteral("none (nodes)") : parts.join(" · ");
}

std::vector<std::pair<int, QString>> MainWindow::drishtiMarks() const
{
    std::vector<std::pair<int, QString>> out;
    if (!m_sidereal || mode() != Natal || (m_varga != D1 && m_varga != MoonChart) || m_sel >= kAsc) return out;
    const Body body = static_cast<Body>(m_sel);
    const int from = static_cast<int>(m_natal.siderealLon(m_natal.get(body).lon) / 30.0);
    for (int off : drishtiOffsets(body))
        out.push_back({ (from + off - 1) % 12, bodyShort(body) + " " + QString::number(off) + (off == 3 ? "rd" : "th") });
    return out;
}

void MainWindow::fillHouses()
{
    const Chart& c = m_natal;
    const auto& col = theme::colors();
    const bool outer = includeOuter();
    const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    auto signOf = [&](const BodyPos& b) { return static_cast<int>(c.siderealLon(b.lon) / 30.0); };
    std::vector<std::pair<int, QString>> marks = drishtiMarks();
    if (marks.empty() && m_sel < kAsc && m_sidereal) {   // keep the houses table informative in other views too
        const Body body = static_cast<Body>(m_sel);
        for (int off : drishtiOffsets(body)) marks.push_back({ (signOf(c.get(body)) + off - 1) % 12, QString() });
    }

    QTableWidget* t = m_houseTable;
    t->clearContents();
    t->setRowCount(12);
    for (int h = 0; h < 12; ++h) {
        const int sign = (ascSign + h) % 12;
        const Body lord = signLord(sign);
        QStringList occ, from;
        for (const BodyPos& b : c.bodies) {
            if (!outer && isOuter(b.body)) continue;
            const int s = signOf(b);
            if (s == sign) occ << bodyShort(b.body);
            for (int off : drishtiOffsets(b.body))
                if ((s + off - 1) % 12 == sign) from << bodyShort(b.body);
        }
        const int lordHouse = (signOf(c.get(lord)) - ascSign + 12) % 12 + 1;
        t->setItem(h, 0, cell(QString::number(h + 1), true, h == 0 ? col.accent : col.text, true));
        t->setItem(h, 1, cell(signShort(sign)));
        t->setItem(h, 2, cell(bodyShort(lord), false, col.text, true));
        t->setItem(h, 3, cell(QString::number(lordHouse), true, col.dim));
        t->setItem(h, 4, cell(occ.isEmpty() ? QString::fromUtf8("—") : occ.join(' '), false, occ.isEmpty() ? col.faint : col.text));
        t->setItem(h, 5, cell(from.isEmpty() ? QString::fromUtf8("—") : from.join(' '), false, from.isEmpty() ? col.faint : col.dim));
        const QString tip = QStringLiteral("House %1 · %2 · lord %3 in house %4").arg(h + 1).arg(signName(sign), bodyName(lord)).arg(lordHouse);
        bool marked = false;
        for (const auto& mk : marks) marked |= mk.first == sign;
        for (int k = 0; k < 6; ++k) {
            t->item(h, k)->setToolTip(tip);
            if (marked) t->item(h, k)->setBackground(col.accentBg);
        }
    }
    fitColumns(t, { 4, 5 });
}

// Sign changes and stations for the year after the transit moment. Cached: the search
// only runs again when the settings change or the transit moment moves more than 30 days.
void MainWindow::fillEvents()
{
    if (!m_sidereal) return;
    const Settings s = currentSettings();
    const double from = m_transit.jdUt;
    const QString key = QStringLiteral("%1/%2/%3").arg(s.ayanamsa).arg(includeOuter()).arg(s.zodiac == Zodiac::Sidereal);
    if (key != m_eventsKey || from < m_eventsFrom || from > m_eventsFrom + 30) {
        Settings es = s;
        es.trueNode = false;   // the true node wobbles across sign borders; ingresses use the mean node
        m_events = findEvents(from - 1, 400, es, includeOuter());
        m_eventsFrom = from;
        m_eventsKey = key;
    }
    const auto& col = theme::colors();
    const int ascSign = static_cast<int>(m_natal.siderealLon(m_natal.asc) / 30.0);
    QTableWidget* t = m_eventTable;
    t->clearContents();
    t->setRowCount(0);
    for (const SkyEvent& e : m_events) {
        if (e.jdUt < from || e.jdUt > from + 365) continue;
        const int r = t->rowCount();
        t->insertRow(r);
        const QDateTime when = QDateTime::fromMSecsSinceEpoch(qint64(std::llround((e.jdUt - 2440587.5) * 86400000.0)), QTimeZone::UTC).toLocalTime();
        QString what;
        switch (e.kind) {
        case SkyEvent::Ingress: what = QString::fromUtf8("→ ") + signName(e.sign) + (e.retro && e.body != Body::Rahu ? " (R)" : ""); break;
        case SkyEvent::StationRetro: what = "stations R · " + formatLonShort(e.lon); break;
        case SkyEvent::StationDirect: what = "stations D · " + formatLonShort(e.lon); break;
        }
        const bool sel = static_cast<int>(e.body) == m_sel || (m_sel == static_cast<int>(Body::Ketu) && e.body == Body::Rahu);
        QString pl = bodyShort(e.body);
        if (e.body == Body::Rahu && e.kind == SkyEvent::Ingress) {
            pl = "Ra/Ke";
            what += " / " + signName((e.sign + 6) % 12);
        }
        t->setItem(r, 0, cell(datefmt::date(when.date(), datefmt::Width::Compact), true, col.dim));
        t->setItem(r, 1, cell(pl, false, col.transit, true));
        t->setItem(r, 2, cell(what, false, e.kind == SkyEvent::StationRetro ? col.bad : col.text));
        t->setItem(r, 3, cell(QString::number((e.sign - ascSign + 12) % 12 + 1), true));
        const QString tip = bodyName(e.body) + " · " + datefmt::dateTime(when) + " local time"
                            + (e.body == Body::Rahu ? QStringLiteral(" · mean node") : QString());
        for (int k = 0; k < 4; ++k) {
            t->item(r, k)->setToolTip(tip);
            if (sel) t->item(r, k)->setBackground(col.accentBg);
        }
    }
    m_eventCaption->setText(QStringLiteral("Sign changes and stations · 12 months from %1 · Moon left out")
                                .arg(datefmt::date(m_transitTime->date())));
    fitColumns(t, { 2 });
}


// ---------------------------------------------------------------------------
// returns

namespace {
double nowJdUt() { return toJd(QDateTime::currentDateTimeUtc(), 0.0); }
} // namespace

int MainWindow::jdToYear(double jdUt, double offsetHours)
{
    int y, m, d;
    double h;
    revJulian(jdUt + offsetHours / 24.0, y, m, d, h);
    return y;
}

bool MainWindow::returnsNeeded() const
{
    return mode() == Returns || m_infoStack->currentIndex() == PageReturn;
}

// The chart's own time zone at a UT moment (IANA rules when the chart has a zone, else its fixed offset).
double MainWindow::profileOffsetAt(double jdUt) const
{
    const Profile& p = doc().profile;
    double off = p.utcOffset;
    if (p.timezone.isEmpty() || !geo::tzdbReady()) return off;
    const QString zone = p.timezone + '|' + QString::number(p.utcOffset);
    if (zone != m_offCacheZone) {
        m_offCache.clear();
        m_offCacheZone = zone;
    }
    const long long key = std::llround(jdUt * 1440.0);
    if (auto hit = m_offCache.find(key); hit != m_offCache.end()) return hit->second;
    if (m_offCache.size() > 20000) m_offCache.clear();
    for (int i = 0; i < 3; ++i) {   // local time depends on the offset we are looking for: iterate
        int y, m, d;
        double h;
        revJulian(jdUt + off / 24.0, y, m, d, h);
        const QDate date(y, m, d);
        if (!date.isValid()) break;
        const int secs = std::clamp(static_cast<int>(h * 3600.0), 0, 86399);
        const geo::TzResult r = geo::offsetAt(p.timezone, date, QTime(0, 0).addSecs(secs));
        if (!r.ok || std::fabs(r.offsetHours - off) < 1e-9) break;
        off = r.offsetHours;
    }
    m_offCache[key] = off;
    return off;
}

QString MainWindow::returnStamp(double jdUt) const
{
    const double off = profileOffsetAt(jdUt);
    return datefmt::jd(jdUt, off, true) + " (UTC" + geo::formatOffset(off) + ")";
}

void MainWindow::setReturnKind(ReturnKind k)
{
    if (k == m_retKind) return;
    m_retKind = k;
    m_retJd = 0;   // switch to the one in effect now
    recalc();
}

void MainWindow::stepReturn(int dir)
{
    if (m_retChartJd <= 0) return;
    const Settings s = currentSettings();
    const double target = m_natal.get(returnBody(m_retKind)).lon;
    const double period = returnPeriodDays(m_retKind);
    m_retJd = dir > 0 ? nextReturn(m_retKind, target, m_retJd + period * 0.5, s)
                      : prevReturn(m_retKind, target, m_retJd - 1e-4, s);
    recalc();
}

void MainWindow::returnNow()
{
    m_retJd = 0;
    recalc();
}

// Finds the return to show (if anything that affects it changed) and casts its chart for the
// birth place. Also lists the returns around it. Cheap enough to run on demand only.
void MainWindow::computeReturn()
{
    const Profile& p = doc().profile;
    const Settings s = currentSettings();
    const QString docKey = QStringLiteral("%1|%2|%3|%4|%5").arg(p.name, p.localTime.toString(Qt::ISODate))
                               .arg(p.latitude, 0, 'f', 6).arg(p.longitude, 0, 'f', 6).arg(p.utcOffset);
    const QString setKey = QStringLiteral("%1|%2|%3|%4|%5").arg(int(s.zodiac)).arg(s.ayanamsa)
                               .arg(QChar::fromLatin1(s.houseSystem)).arg(s.trueNode).arg(int(m_retKind));
    const double target = m_natal.get(returnBody(m_retKind)).lon;
    const double period = returnPeriodDays(m_retKind);

    if (docKey != m_retDocKey) m_retJd = 0;   // another chart: start from now
    if (m_retJd <= 0) m_retJd = prevReturn(m_retKind, target, nowJdUt() + 1e-7, s);
    else if (setKey != m_retSetKey) m_retJd = nextReturn(m_retKind, target, m_retJd - period * 0.3, s);   // re-snap
    else if (m_retJd == m_retChartJd) return;   // up to date
    m_retDocKey = docKey;
    m_retSetKey = setKey;

    m_return = computeChart(m_retJd, p.latitude, p.longitude, s);
    m_retChartJd = m_retJd;
    m_retNextJd = nextReturn(m_retKind, target, m_retJd + period * 0.5, s);

    // the shown return with 4 before and 7 after it
    std::vector<double> before, after;
    double t = m_retJd;
    for (int i = 0; i < 4; ++i) before.push_back(t = prevReturn(m_retKind, target, t - 1e-4, s));
    after.push_back(m_retNextJd);
    t = m_retNextJd;
    for (int i = 0; i < 6; ++i) after.push_back(t = nextReturn(m_retKind, target, t + period * 0.5, s));
    m_retListJd.assign(before.rbegin(), before.rend());
    m_retListJd.push_back(m_retJd);
    m_retListJd.insert(m_retListJd.end(), after.begin(), after.end());
}

void MainWindow::fillReturnBar()
{
    if (m_retChartJd <= 0) {
        m_retLabel->setText(QString::fromUtf8("—"));
        m_retNowChip->setVisible(false);
        return;
    }
    const double now = nowJdUt();
    const bool solar = m_retKind == ReturnKind::Solar;
    const int age = static_cast<int>(std::floor((m_retJd - m_natal.jdUt) / 365.2564 + (solar ? 0.5 : 0.0)));
    const int number = static_cast<int>(std::floor((m_retJd - m_natal.jdUt) / returnPeriodDays(m_retKind) + 0.5));
    const QString head = solar ? QStringLiteral("Solar return %1").arg(jdToYear(m_retJd, profileOffsetAt(m_retJd)))
                               : QStringLiteral("Lunar return #%1").arg(number);
    m_retLabel->setText(head);
    m_retLabel->setToolTip(returnStamp(m_retJd) + QStringLiteral(" · age %1\nIn effect until the next return: ").arg(age)
                           + returnStamp(m_retNextJd));
    m_retNowChip->setVisible(now >= m_retJd && now < m_retNextJd);
    {
        int y, mo, d;
        double h;
        revJulian(m_retJd + profileOffsetAt(m_retJd) / 24.0, y, mo, d, h);
        const QDate retDay(y, mo, d);
        revJulian(m_retNextJd + profileOffsetAt(m_retNextJd) / 24.0, y, mo, d, h);
        const QDate nextDay(y, mo, d);
        const QDate picked = m_retDate->date();
        const bool was = m_loading;
        m_loading = true;
        if (!(picked >= retDay && picked < nextDay)) m_retDate->setDate(retDay);
        m_loading = was;
    }
    const bool was = m_loading;
    m_loading = true;
    (solar ? m_retSolar : m_retLunar)->setChecked(true);
    m_loading = was;
}

CardData MainWindow::returnCard(int id) const
{
    CardData card;
    const Chart& r = m_return;
    const Chart& c = m_natal;
    const QString dash = QString::fromUtf8("—");
    const int rAsc = static_cast<int>(r.siderealLon(r.asc) / 30.0);
    const int nAsc = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    // Vedic: whole signs from the ascendant; Western: house cusps
    auto retHouse = [&](double lon) { return m_sidereal ? (static_cast<int>(r.siderealLon(lon) / 30.0) - rAsc + 12) % 12 + 1 : r.houseOf(lon); };
    auto natHouse = [&](double lon) { return m_sidereal ? (static_cast<int>(c.siderealLon(lon) / 30.0) - nAsc + 12) % 12 + 1 : c.houseOf(lon); };
    auto shown = [&](const Chart& ch, double lon) { return m_sidereal ? ch.siderealLon(lon) : lon; };

    if (id == kAsc || id == kMc) {
        const double lon = id == kAsc ? r.asc : r.mc;
        card.title = id == kAsc ? QStringLiteral("Return Ascendant") : QStringLiteral("Return Midheaven");
        card.full = formatLonShort(shown(r, lon));
        card.rows.push_back({ "Natal H", QString::number(natHouse(lon)) });
        card.rows.push_back({ "Ruler", bodyName(signLord(static_cast<int>(shown(r, lon) / 30.0))) });
        if (!m_sidereal) addAngleAspectRows(card, angleAspects(r, r.asc, r.mc, includeOuter(), natalOrbScale()), id == kMc);
        return card;
    }
    const Body body = static_cast<Body>(id);
    const BodyPos& b = r.get(body);
    const bool retro = b.retro() && !isNode(body);
    const double lon = shown(r, b.lon);
    card.title = bodyName(body) + " (return)";
    card.full = formatLonShort(lon) + (retro ? " R" : "") + " · H" + QString::number(retHouse(b.lon));
    card.rows.push_back({ "Return H", QString::number(retHouse(b.lon)) });
    card.rows.push_back({ "Natal H", QString::number(natHouse(b.lon)) });
    if (m_sidereal) {
        const NakshatraInfo n = nakshatraOf(lon);
        card.rows.push_back({ "Nakshatra", nakshatraName(n.index) + " " + QString::number(n.pada) + " · " + bodyShort(n.lord) });
        const Dignity dg = dignityOf(body, lon);
        card.rows.push_back({ "Dignity", dg == Dignity::None ? dash : dignityName(dg) });
    }
    card.rows.push_back({ "Speed", speedText(b.speed, false) + QString::fromUtf8("°/d") + (retro ? " R" : "") });
    card.rows.push_back({ "Natal pos", formatLonShort(shown(c, c.get(body).lon)) });
    if (!m_sidereal) {
        QStringList asp;
        for (const Aspect& a : natalAspects(r, includeOuter(), natalOrbScale()))
            if (a.a == body || a.b == body)
                asp << aspectShort(a.def->type) + " " + shortName(a.a == body ? a.b : a.a, true) + " " + formatDeg(a.orb) + (a.applying ? "a" : "s");
        for (const AngleAspect& a : angleAspects(r, r.asc, r.mc, includeOuter(), natalOrbScale()))
            if (a.body == body) asp << aspectShort(a.def->type) + (a.mc ? " Mc " : " As ") + formatDeg(a.orb) + (a.applying ? "a" : "s");
        card.rows.push_back({ "Aspects", asp.isEmpty() ? QString::fromUtf8("—") : asp.join(" · ") });
    }
    return card;
}

void MainWindow::fillReturnPanel()
{
    if (!returnsNeeded() || m_retChartJd <= 0) return;
    const auto& col = theme::colors();
    const Chart& r = m_return;
    const Chart& c = m_natal;
    const bool outer = includeOuter();
    const bool solar = m_retKind == ReturnKind::Solar;
    const int rAsc = static_cast<int>(r.siderealLon(r.asc) / 30.0);
    const int nAsc = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    auto retHouse = [&](double lon) { return m_sidereal ? (static_cast<int>(r.siderealLon(lon) / 30.0) - rAsc + 12) % 12 + 1 : r.houseOf(lon); };
    auto natHouse = [&](double lon) { return m_sidereal ? (static_cast<int>(c.siderealLon(lon) / 30.0) - nAsc + 12) % 12 + 1 : c.houseOf(lon); };
    auto shown = [&](double lon) { return m_sidereal ? r.siderealLon(lon) : lon; };

    QString caption = (solar ? QStringLiteral("Solar return") : QStringLiteral("Lunar return")) + " · "
                      + returnStamp(m_retJd) + " · birth place · in effect until " + returnStamp(m_retNextJd);
    const bool showProf = solar && !m_sidereal;
    const Profection pf = showProf ? profection() : Profection { 0, 0, 0, Body::Sun };
    if (showProf) {
        const BodyPos& lr = r.get(pf.lord);
        const BodyPos& ln = c.get(pf.lord);
        QStringList inSign;
        for (const BodyPos& b : c.bodies)
            if ((outer || !isOuter(b.body)) && static_cast<int>(b.lon / 30.0) == pf.sign) inSign << shortName(b.body, true);
        caption += QStringLiteral("\nProfection: H%1 %2 · year lord %3 — in return %4 H%5 · natal %6 H%7 · natal planets in %8: %9")
                       .arg(pf.house).arg(signName(pf.sign), bodyName(pf.lord))
                       .arg(formatLonShort(lr.lon) + (lr.retro() && !isNode(pf.lord) ? " R" : "")).arg(r.houseOf(lr.lon))
                       .arg(formatLonShort(ln.lon)).arg(c.houseOf(ln.lon))
                       .arg(signShort(pf.sign), inSign.isEmpty() ? QString::fromUtf8("none") : inSign.join(' '));
    }
    m_retCaption->setText(caption);

    // positions in the return chart
    QTableWidget* t = m_retTable;
    t->clearContents();
    t->setColumnCount(5);
    t->setHorizontalHeaderLabels({ "PL", "POSITION", "RET H", "NATAL H", m_sidereal ? "NAKSHATRA" : "SPEED" });
    t->horizontalHeaderItem(2)->setToolTip("House in the return chart");
    t->horizontalHeaderItem(3)->setToolTip("House of the natal chart that this falls in");
    std::vector<const BodyPos*> bodies;
    for (const BodyPos& b : r.bodies)
        if (outer || !isOuter(b.body)) bodies.push_back(&b);
    t->setRowCount(static_cast<int>(bodies.size()) + (m_sidereal ? 1 : 2));
    int row = 0;
    auto addRow = [&](int id, const QString& label, double lon, const QString& last, bool accent, bool retro) {
        const bool yearLord = showProf && id == static_cast<int>(pf.lord);
        t->setItem(row, 0, cell(label + (yearLord ? QString::fromUtf8(" ★") : QString()), false, accent || yearLord ? col.accent : col.text, true));
        t->item(row, 0)->setData(Qt::UserRole, id);
        if (yearLord) t->item(row, 0)->setToolTip("Lord of the year (profection)");
        t->setItem(row, 1, cell(formatLonShort(shown(lon)) + (retro ? " R" : ""), true));
        t->setItem(row, 2, cell(QString::number(retHouse(lon)), true));
        t->setItem(row, 3, cell(QString::number(natHouse(lon)), true, col.dim));
        t->setItem(row, 4, cell(last, !m_sidereal, col.dim));
        ++row;
    };
    addRow(kAsc, m_sidereal ? "Asc" : "As", r.asc, m_sidereal ? compactNakshatra(nakshatraName(nakshatraOf(shown(r.asc)).index)) : QString(), true, false);
    for (const BodyPos* b : bodies) {
        const bool retro = b->retro() && !isNode(b->body);
        addRow(static_cast<int>(b->body), m_sidereal ? bodyShort(b->body) : bodyGlyph(b->body) + QChar(0xFE0E) + " " + shortName(b->body, true),
               b->lon, m_sidereal ? compactNakshatra(nakshatraName(nakshatraOf(shown(b->lon)).index)) : speedText(b->speed, retro), false, retro);
    }
    if (!m_sidereal) addRow(kMc, "Mc", r.mc, QString(), true, false);
    fitColumns(t, { 1 });

    // the returns around the shown one
    const double now = nowJdUt();
    QTableWidget* l = m_retList;
    l->clearContents();
    l->setRowCount(static_cast<int>(m_retListJd.size()));
    l->horizontalHeaderItem(0)->setText(solar ? "YEAR" : "#");
    for (int i = 0; i < static_cast<int>(m_retListJd.size()); ++i) {
        const double jd = m_retListJd[i];
        const double end = i + 1 < static_cast<int>(m_retListJd.size()) ? m_retListJd[i + 1] : jd + returnPeriodDays(m_retKind);
        const bool shownRow = std::fabs(jd - m_retJd) < 1e-6;
        const bool current = now >= jd && now < end;
        const double off = profileOffsetAt(jd);
        const int number = static_cast<int>(std::floor((jd - c.jdUt) / returnPeriodDays(m_retKind) + 0.5));
        const int age = static_cast<int>(std::floor((jd - c.jdUt) / 365.2564 + (solar ? 0.5 : 0.0)));
        l->setItem(i, 0, cell(solar ? QString::number(jdToYear(jd, off)) : QString::number(number), true, shownRow ? col.accent : col.text, true));
        l->setItem(i, 1, cell(datefmt::jd(jd, off, true, datefmt::Width::Compact), true));
        l->setItem(i, 2, cell(QString::number(age), true, col.dim));
        l->setItem(i, 3, cell(current ? QStringLiteral("now") : QString(), false, col.accent, true));
        for (int k = 0; k < 4; ++k) {
            l->item(i, k)->setToolTip(returnStamp(jd) + (current ? QStringLiteral(" · in effect now") : QString()));
            if (shownRow) l->item(i, k)->setBackground(col.accentBg);
        }
    }
    fitColumns(l, { 1 });
    for (int i = 0; i < l->rowCount(); ++i)
        if (std::fabs(m_retListJd[i] - m_retJd) < 1e-6) l->scrollToItem(l->item(i, 0), QAbstractItemView::PositionAtCenter);
}

double MainWindow::natalOrbScale() const
{
    return m_natalOrb->value() / 8.0;
}


MainWindow::RetOverlay MainWindow::retOverlay() const
{
    if (m_ovTransits->isChecked()) return OvTransits;
    if (m_ovNatal->isChecked()) return OvNatal;
    return OvNone;
}

// A transiting planet (Transit time) seen against the return chart: its house there,
// its aspects to the return planets, and where it stands natally.
CardData MainWindow::returnTransitCard(int id) const
{
    CardData card;
    const Body body = static_cast<Body>(id);
    const Chart& r = m_return;
    const Chart& tr = m_transit;
    const Chart& c = m_natal;
    const QString dash = QString::fromUtf8("—");
    const BodyPos& t = tr.get(body);
    const bool retro = t.retro() && !isNode(body);
    card.title = bodyName(body) + " (transit)";
    if (m_sidereal) {
        const double sid = tr.siderealLon(t.lon);
        const int sign = static_cast<int>(sid / 30.0);
        const int rAsc = static_cast<int>(r.siderealLon(r.asc) / 30.0);
        const int nAsc = static_cast<int>(c.siderealLon(c.asc) / 30.0);
        const NakshatraInfo n = nakshatraOf(sid);
        QStringList retIn;
        for (const BodyPos& b : r.bodies)
            if ((includeOuter() || !isOuter(b.body)) && static_cast<int>(r.siderealLon(b.lon) / 30.0) == sign) retIn << bodyShort(b.body);
        card.full = formatLonShort(sid) + (retro ? " R" : "");
        card.rows.push_back({ "Nakshatra", nakshatraName(n.index) + " " + QString::number(n.pada) + " · " + bodyShort(n.lord) });
        card.rows.push_back({ "Speed", speedText(t.speed, false) + QString::fromUtf8("°/d") + (retro ? " R" : "") });
        card.rows.push_back({ "Return H", QString::number((sign - rAsc + 12) % 12 + 1) });
        card.rows.push_back({ "Return in", retIn.isEmpty() ? dash : retIn.join(' ') });
        card.rows.push_back({ "Natal H", QString::number((sign - nAsc + 12) % 12 + 1) });
    } else {
        QStringList hits;
        for (const Aspect& a : transitAspects(tr, r, includeOuter(), outerOrb()))
            if (a.a == body)
                hits << aspectShort(a.def->type) + " r." + shortName(a.b, true) + " " + formatDeg(a.orb) + (a.applying ? "a" : "s");
        for (const AngleAspect& a : angleAspects(tr, r.asc, r.mc, includeOuter(), 1.0, outerOrb()))
            if (a.body == body)
                hits << aspectShort(a.def->type) + (a.mc ? " r.Mc " : " r.As ") + formatDeg(a.orb) + (a.applying ? "a" : "s");
        card.full = formatLonShort(t.lon) + (retro ? " R" : "");
        card.rows.push_back({ "Speed", speedText(t.speed, false) + QString::fromUtf8("°/d") + (retro ? " R" : "") });
        card.rows.push_back({ "Return H", QString::number(r.houseOf(t.lon)) });
        card.rows.push_back({ "To return", hits.isEmpty() ? dash : hits.join(" · ") });
        card.rows.push_back({ "Natal H", QString::number(c.houseOf(t.lon)) });
    }
    return card;
}


// The chart shows a second set of planets: the wheel's outer ring, or the blue planets of the
// South / North Indian chart (transits, or the overlaid chart in Returns).
bool MainWindow::hasOuterRing() const
{
    if (outerMode(mode())) return true;
    return mode() == Returns && m_retChartJd > 0 && retOverlay() != OvNone;
}

const Chart& MainWindow::shownChart() const
{
    return (mode() == Returns && m_retChartJd > 0) ? m_return : m_natal;
}

double MainWindow::transitClockOffset() const
{
    const QDateTime dt = m_transitTime->dateTime();
    return QDateTime(dt.date(), dt.time(), QTimeZone::LocalTime).offsetFromUtc() / 3600.0;
}

// The selected point as it appears in the chart on screen: natal, return, or a planet of the outer ring.
CardData MainWindow::selectedCard() const
{
    if (m_sidereal) {
        const bool ret = mode() == Returns && m_retChartJd > 0;
        const RetOverlay ov = retOverlay();
        if (m_sel < kAsc && m_selOuter) {   // a blue planet
            if (outerMode(mode())) return transitCard(m_sel);
            if (ret && ov == OvNatal) return returnCard(m_sel);         // natal inside, return (blue) outside
            if (ret && ov == OvTransits) return returnTransitCard(m_sel);
        }
        if (ret && ov == OvNatal && m_sel < kAsc) return natalCard(m_sel);   // the inner (natal) planet
        if (ret) return returnCard(m_sel);
        return natalCard(m_sel);
    }
    {
        const bool ret = mode() == Returns && m_retChartJd > 0;
        if (m_selOuter && m_sel < kAsc) {
            if (outerMode(mode())) return transitCard(m_sel);
            if (ret && retOverlay() == OvNatal) return natalCard(m_sel);
            if (ret && retOverlay() == OvTransits) return returnTransitCard(m_sel);
        }
        if (ret) return returnCard(m_sel);
    }
    return natalCard(m_sel);
}


MainWindow::Profection MainWindow::profection() const
{
    const Chart& c = m_natal;
    Profection pf;
    pf.age = static_cast<int>(std::floor((m_retJd - c.jdUt) / 365.2564 + 0.5));   // completed years at the return
    pf.sign = ((static_cast<int>(c.asc / 30.0) + pf.age) % 12 + 12) % 12;
    pf.house = (pf.age % 12 + 12) % 12 + 1;
    pf.lord = signLord(pf.sign);   // traditional rulers
    return pf;
}


// The return in effect on a calendar day of the chart's time zone: the last return up to the end of that day.
void MainWindow::returnOnDate(const QDate& day)
{
    if (m_docs.empty() || !day.isValid()) return;
    const Profile& p = doc().profile;
    double off = p.utcOffset;
    double endOfDay = julianDayUt(day.year(), day.month(), day.day(), 24.0, off);
    off = profileOffsetAt(endOfDay);
    endOfDay = julianDayUt(day.year(), day.month(), day.day(), 24.0, off);
    const Settings s = currentSettings();
    const double target = m_natal.get(returnBody(m_retKind)).lon;
    double jd = prevReturn(m_retKind, target, endOfDay, s);
    if (jd < m_natal.jdUt) jd = nextReturn(m_retKind, target, m_natal.jdUt + 1e-4, s);   // nothing before birth
    m_retJd = jd;
    recalc();
}


// ---------------------------------------------------------------------------
// Gochara: Moorthy Nirnaya transit score over a range of years (Vedic)

QWidget* MainWindow::buildGocharaPage()
{
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto* bar = new QWidget;
    bar->setObjectName("panelHeader");
    bar->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(10, 6, 10, 6);
    h->setSpacing(6);
    auto faint = [](const QString& t) {
        auto* l = new QLabel(t);
        l->setProperty("role", "faint");
        l->setFont(theme::uiFont(11));
        return l;
    };
    auto yearBox = [] {
        auto* sb = new QSpinBox;
        sb->setRange(1800, 2399);
        sb->setKeyboardTracking(false);   // recompute on Enter / focus out / arrows, not on every digit
        sb->setFont(theme::monoFont(12));
        sb->setFixedWidth(72);
        return sb;
    };
    h->addWidget(faint("Years"));
    m_gFrom = yearBox();
    m_gTo = yearBox();
    m_gFrom->setToolTip("First year (from 1 January)");
    m_gTo->setToolTip("Last year (to 31 December)");
    h->addWidget(m_gFrom);
    h->addWidget(faint(QString::fromUtf8("–")));
    h->addWidget(m_gTo);
    h->addSpacing(12);

    h->addWidget(faint("Planets"));
    auto* pw = new QWidget;
    pw->setObjectName("seg");
    pw->setAttribute(Qt::WA_StyledBackground);
    auto* ph = new QHBoxLayout(pw);
    ph->setContentsMargins(0, 0, 0, 0);
    ph->setSpacing(0);
    for (Body b : { Body::Sun, Body::Mars, Body::Mercury, Body::Jupiter, Body::Venus, Body::Saturn, Body::Rahu, Body::Ketu }) {
        auto* btn = new QToolButton;
        btn->setText(bodyShort(b));
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFixedWidth(42);
        btn->setToolTip(bodyName(b) + QStringLiteral(" · ")
                        + (gocharaBenefic(b) ? QStringLiteral("benefic: Swarna best, then Rajatha, Tamra, Loha")
                                             : QStringLiteral("malefic: Rajatha best, then Tamra, Loha, Swarna")));
        ph->addWidget(btn);
        m_gPlanets.push_back({ b, btn });
        connect(btn, &QToolButton::toggled, this, [this] { if (!m_loading && mode() == Gochara) fillGochara(); });
    }
    h->addWidget(pw);
    h->addSpacing(12);

    h->addWidget(faint("Count from"));
    QList<QToolButton*> rb;
    QWidget* refSeg = segmented({ "Moon sign", "Lagna" }, rb);
    m_gRefMoon = rb[0];
    m_gRefLagna = rb[1];
    m_gRefMoon->setChecked(true);
    m_gRefMoon->setToolTip("Count houses and the Moorthy from the natal Moon sign (Janma Rasi), as the book does");
    m_gRefLagna->setToolTip("Count houses and the Moorthy from the natal Lagna sign instead");
    refSeg->setFixedWidth(150);
    h->addWidget(refSeg);
    h->addSpacing(12);

    h->addWidget(faint("Moorthy scale"));
    QList<QToolButton*> sb;
    QWidget* scaleSeg = segmented({ QString::fromUtf8("1 ¾ ½ ¼"), QString::fromUtf8("Halving") }, sb);
    m_gLinear = sb[0];
    m_gHalving = sb[1];
    m_gLinear->setChecked(true);
    m_gLinear->setToolTip("Moorthy fractions 1, 3/4, 1/2, 1/4 (Table-17 and p. 334)");
    m_gHalving->setToolTip("Moorthy fractions 1, 1/2, 1/4, 1/8 (the prose of ch. 25)");
    scaleSeg->setFixedWidth(150);
    h->addWidget(scaleSeg);
    h->addStretch(1);
    v->addWidget(bar);

    for (QSpinBox* s : { m_gFrom, m_gTo })
        connect(s, &QSpinBox::valueChanged, this, [this] { if (!m_loading && mode() == Gochara) fillGochara(); });
    for (QToolButton* b : { m_gRefMoon, m_gRefLagna, m_gLinear, m_gHalving })
        connect(b, &QToolButton::toggled, this, [this](bool on) { if (on && !m_loading && mode() == Gochara) fillGochara(); });

    m_gGraph = new GocharaGraph;
    v->addWidget(m_gGraph, 1);
    return page;
}

void MainWindow::fillGochara()
{
    if (m_docs.empty()) return;
    const Settings s = currentSettings();
    int from = m_gFrom->value(), to = m_gTo->value();
    if (from > to) std::swap(from, to);
    to = std::min(to, from + 150);
    const bool lagna = m_gRefLagna->isChecked();
    const bool halving = m_gHalving->isChecked();
    const double refLon = m_natal.siderealLon(lagna ? m_natal.asc : m_natal.get(Body::Moon).lon);
    const int ref = static_cast<int>(normDeg(refLon) / 30.0) % 12;

    auto yearStart = [this](int y) {
        const double off = profileOffsetAt(julianDayUt(y, 1, 1, 0.0, 0.0));
        return julianDayUt(y, 1, 1, 0.0, off);
    };
    const double startJd = yearStart(from), endJd = yearStart(to + 1);

    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7")
                            .arg(m_natal.jdUt, 0, 'f', 6).arg(s.ayanamsa).arg(s.trueNode).arg(from).arg(to).arg(ref)
                            .arg(int(s.zodiac));
    if (key != m_gKey) {
        m_gCache.clear();
        m_gKey = key;
    }

    std::vector<GocharaGraph::Lane> lanes;
    QStringList names;
    bool busy = false;
    for (const auto& [b, btn] : m_gPlanets) {
        if (!btn->isChecked()) continue;
        auto it = m_gCache.find(int(b));
        if (it == m_gCache.end()) {
            if (!busy) {
                QApplication::setOverrideCursor(Qt::WaitCursor);
                busy = true;
            }
            if (b == Body::Ketu) {   // Ketu mirrors Rahu: reuse (or fill) Rahu's entry
                auto r = m_gCache.find(int(Body::Rahu));
                if (r == m_gCache.end()) r = m_gCache.emplace(int(Body::Rahu), gocharaIngresses(Body::Rahu, startJd, endJd, ref, s)).first;
                it = m_gCache.emplace(int(b), ketuFromRahu(r->second, ref)).first;
            } else {
                it = m_gCache.emplace(int(b), gocharaIngresses(b, startJd, endJd, ref, s)).first;
            }
        }
        lanes.push_back({ b, it->second });
        names << bodyShort(b);
    }
    if (busy) QApplication::restoreOverrideCursor();

    const double nowJd = toJd(QDateTime::currentDateTimeUtc(), 0.0);
    m_gGraph->setData(std::move(lanes), from, to, nowJd, halving, [this](double jd) { return profileOffsetAt(jd); });

    m_centerTitle->setText("Gochara · Moorthy Nirnaya");
    const double share = names.isEmpty() ? 0.0 : 1.0 / names.size();
    m_centerSub->setText(names.isEmpty()
        ? QStringLiteral("no planets selected")
        : QStringLiteral("from %1 %2 · %3 · Moorthy only, each planet %4 × fraction · 0 line = %5 of 1.000 (two best Moorthys above, two worst below)")
              .arg(lagna ? QStringLiteral("Lagna") : QStringLiteral("Moon sign"), signName(ref), names.join(' '))
              .arg(share, 0, 'f', 3).arg(moorthyNeutral(halving), 0, 'f', 3));
}

// ---------------------------------------------------------------------------
// off-screen snapshots

void MainWindow::applySnapshotArgs(const QStringList& args)
{
    m_noSave = true;
    for (const QString& a : args) {
        if (a == "--tropical") setSidereal(false);
        else if (a == "--sidereal") setSidereal(true);
    }
    for (const QString& a : args) {
        if (a.startsWith("--mode=")) {
            setMode(static_cast<Mode>(a.mid(7).toInt()));
        } else if (a.startsWith("--info=")) {
            for (int i = 0; i < m_infoTabs->count(); ++i)
                if (m_infoTabs->tabText(i).compare(a.mid(7), Qt::CaseInsensitive) == 0) m_infoTabs->setCurrentIndex(i);
        } else if (a.startsWith("--lines=")) {
            const QString v = a.mid(8);
            m_actLinesTN->setChecked(v.contains("tn"));
            m_actLinesTT->setChecked(v.contains("tt"));
            recalc();
        } else if (a == "--minor" || a == "--majoronly") {
            m_chkMajorOnly->setChecked(a == "--majoronly");
        } else if (a == "--noglyphs") {
            m_chkAspGlyphs->setChecked(false);
        } else if (a.startsWith("--orb=")) {
            m_transitOrb->setValue(a.mid(6).toDouble());
        } else if (a.startsWith("--natalorb=")) {
            m_natalOrb->setValue(a.mid(11).toDouble());
        } else if (a.startsWith("--overlay=")) {
            const QString v = a.mid(10);
            (v == "natal" ? m_ovNatal : v == "transits" ? m_ovTransits : m_ovNone)->setChecked(true);
        } else if (a == "--arc") {
            m_progArcBtn->setChecked(true);
        } else if (a.startsWith("--lun=")) {
            const QString v = a.mid(6);
            (v == "new" ? m_lunNew : v == "full" ? m_lunFull : v == "ecl" ? m_lunEcl : m_lunAll)->setChecked(true);
        } else if (a.startsWith("--select=")) {
            selectBody(a.mid(9).toInt());
        }
    }
}

// ---------------------------------------------------------------------------
// progressions & lunations

QString MainWindow::outerWord() const
{
    switch (mode()) {
    case Progressions: return progMethod() == ProgMethod::Secondary ? QStringLiteral("progressed") : QStringLiteral("directed");
    case Lunations: return QStringLiteral("lunation");
    default: return QStringLiteral("transit");
    }
}

QString MainWindow::outerAbbr() const
{
    switch (mode()) {
    case Progressions: return progMethod() == ProgMethod::Secondary ? QStringLiteral("pr") : QStringLiteral("dir");
    case Lunations: return QStringLiteral("ln");
    default: return QStringLiteral("tr");
    }
}

ProgMethod MainWindow::progMethod() const
{
    return m_progArcBtn && m_progArcBtn->isChecked() ? ProgMethod::SolarArc : ProgMethod::Secondary;
}

bool MainWindow::lunationsNeeded() const
{
    return mode() == Lunations || m_infoStack->currentIndex() == PageLunations;
}

bool MainWindow::lunKeep(const Lunation& l) const
{
    if (m_lunNew->isChecked()) return !l.full;
    if (m_lunFull->isChecked()) return l.full;
    if (m_lunEcl->isChecked()) return l.eclipse != Eclipse::None;
    return true;
}

Lunation MainWindow::keptLunation(double jd, int dir) const
{
    // windows of 200 days hold at least one eclipse season
    const double w = 200.0;
    for (int k = 0; k < 15; ++k) {
        if (dir < 0) {
            const auto v = findLunations(jd - w * (k + 1), jd - w * k - (k == 0 ? 1e-6 : 0.0));
            for (auto it = v.rbegin(); it != v.rend(); ++it)
                if (lunKeep(*it)) return *it;
        } else {
            const auto v = findLunations(jd + w * k, jd + w * (k + 1));
            for (const Lunation& l : v)
                if (lunKeep(l)) return l;
        }
    }
    return dir < 0 ? prevLunation(jd) : nextLunation(jd);
}

void MainWindow::computeLunation()
{
    const QString filter = m_lunNew->isChecked() ? "n" : m_lunFull->isChecked() ? "f" : m_lunEcl->isChecked() ? "e" : "a";
    if (m_lunJd <= 0) {
        m_lun = keptLunation(nowJdUt(), -1);
    } else {
        // the shown one, if it still passes the filter; otherwise the latest kept one before it
        const auto v = findLunations(m_lunJd - 0.5, m_lunJd + 0.5);
        if (!v.empty() && lunKeep(v.front())) m_lun = v.front();
        else m_lun = keptLunation(m_lunJd + 1e-6, -1);
    }
    m_lunJd = m_lun.jdUt;
    const QString key = filter + QString::number(m_lunJd, 'f', 6);
    if (key == m_lunKey) return;
    m_lunKey = key;
    m_lunNextJd = keptLunation(m_lunJd + 1e-4, 1).jdUt;
    // the list around the shown one: a year either side (eclipses: three years)
    const double span = m_lunEcl->isChecked() ? 3 * 365.25 : 200.0;
    m_lunList.clear();
    for (const Lunation& l : findLunations(m_lunJd - span, m_lunJd + span))
        if (lunKeep(l)) m_lunList.push_back(l);
}

void MainWindow::stepLunation(int dir)
{
    if (m_lunJd <= 0) computeLunation();
    m_lunJd = keptLunation(dir > 0 ? m_lunJd + 1e-4 : m_lunJd - 1e-4, dir).jdUt;
    recalc();
}

void MainWindow::lunationNow()
{
    m_lunJd = 0;
    recalc();
}

double MainWindow::lunationMoonLon(double jd) const
{
    const BodyPos b = bodyAt(jd, Body::Moon, currentSettings());
    return b.lon;
}

void MainWindow::fillLunationBar()
{
    const double now = nowJdUt();
    const double moon = lunationMoonLon(m_lun.jdUt);
    m_lunLabel->setText(lunationName(m_lun) + "  " + formatLonShort(moon) + "  ·  "
                        + datefmt::jd(m_lun.jdUt, profileOffsetAt(m_lun.jdUt), true));
    m_lunNowChip->setVisible(now >= m_lun.jdUt && now < m_lunNextJd);
}

void MainWindow::fillLunationPanel()
{
    if (!lunationsNeeded() || m_lunList.empty() || !m_lunTable) return;
    const auto& col = theme::colors();
    const Chart& c = m_natal;
    const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    const double now = nowJdUt();
    m_lunCaption->setText(QStringLiteral("%1 · cast for the birth place · times in the chart's time zone · natal house of the Moon")
                              .arg(m_lunEcl->isChecked() ? QStringLiteral("Eclipses") : m_lunNew->isChecked() ? QStringLiteral("New moons")
                                   : m_lunFull->isChecked() ? QStringLiteral("Full moons") : QStringLiteral("New and full moons")));
    QTableWidget* t = m_lunTable;
    const bool was = m_loading;
    m_loading = true;
    t->clearContents();
    t->setRowCount(static_cast<int>(m_lunList.size()));
    int shownRow = -1;
    for (int i = 0; i < static_cast<int>(m_lunList.size()); ++i) {
        const Lunation& l = m_lunList[i];
        const double end = i + 1 < static_cast<int>(m_lunList.size()) ? m_lunList[i + 1].jdUt : m_lunNextJd;
        const bool shown = std::fabs(l.jdUt - m_lunJd) < 1e-6;
        const bool current = now >= l.jdUt && now < end;
        if (shown) shownRow = i;
        const double moon = lunationMoonLon(l.jdUt);
        const int house = m_sidereal ? (static_cast<int>(moon / 30.0) - ascSign + 12) % 12 + 1 : c.houseOf(moon);
        const QColor kc = l.eclipse != Eclipse::None ? col.bad : l.full ? col.text : col.dim;
        const QString kind = l.eclipse != Eclipse::None ? lunationName(l)
                             : l.full ? QStringLiteral("Full") : QStringLiteral("New");
        t->setItem(i, 0, cell(datefmt::jd(l.jdUt, profileOffsetAt(l.jdUt), true, datefmt::Width::Compact), true, shown ? col.accent : col.text, shown));
        t->setItem(i, 1, cell(kind, false, kc, l.eclipse != Eclipse::None));
        t->setItem(i, 2, cell(formatLonShort(moon), true));
        t->setItem(i, 3, cell(QString::number(house), true));
        t->setItem(i, 4, cell(current ? QStringLiteral("now") : QString(), false, col.accent, true));
        for (int k = 0; k < 5; ++k) {
            t->item(i, k)->setToolTip(lunationName(l) + " · " + returnStamp(l.jdUt) + (current ? QStringLiteral(" · in effect now") : QString()));
            if (shown) t->item(i, k)->setBackground(col.accentBg);
        }
    }
    fitColumns(t, { 1 });
    if (shownRow >= 0) t->scrollToItem(t->item(shownRow, 0), QAbstractItemView::PositionAtCenter);
    m_loading = was;
}

double MainWindow::outerOrb() const
{
    return mode() == Progressions ? m_orbPr : mode() == Lunations ? m_orbLn : m_orbTr;
}

double& MainWindow::outerOrbSlot()
{
    return mode() == Progressions ? m_orbPr : mode() == Lunations ? m_orbLn : m_orbTr;
}

QString MainWindow::snapshotProbe(const QStringList& args)
{
    for (const QString& a : args) {
        if (!a.startsWith("--hoverline=")) continue;
        const QStringList v = a.mid(12).split(',');
        if (v.size() != 2) return QStringLiteral("bad --hoverline");
        return m_wheel->probeLine(v[0].toInt(), v[1].toInt());
    }
    return {};
}

// ---------------------------------------------------------------------------
// Gochara vedha (Vedic Transits)

void MainWindow::fillVedha()
{
    if (!m_vedhaTable) return;
    QTableWidget* t = m_vedhaTable;
    t->clearContents();
    t->setRowCount(0);
    if (!m_sidereal || mode() != Transits) return;
    const auto& col = theme::colors();
    const Chart& c = m_natal;
    const int moonSign = static_cast<int>(c.siderealLon(c.get(Body::Moon).lon) / 30.0);
    m_vedhaCaption->setText(QStringLiteral("Gochara vedha (Phaladeepika) · houses from the natal Moon sign (%1) · transits at the Transit time")
                                .arg(signName(moonSign)));
    const QString dash = QString::fromUtf8("—");
    for (const GocharaVedha& v : gocharaVedha(m_transit, moonSign)) {
        const int r = t->rowCount();
        t->insertRow(r);
        t->setItem(r, 0, cell(bodyShort(v.body), false, col.transit, true));
        t->item(r, 0)->setData(Qt::UserRole, static_cast<int>(v.body));
        t->setItem(r, 1, cell(signName(v.sign).left(3)));
        t->setItem(r, 2, cell(QString::number(v.house), true));
        t->setItem(r, 3, cell(v.good ? QStringLiteral("good") : QStringLiteral("not good"), false, v.good ? col.good : col.dim));
        t->setItem(r, 4, cell(v.good ? QString::number(v.vedhaHouse) : dash, true, v.good ? QColor() : col.dim));
        QString res;
        QColor rc;
        QStringList ex;
        for (Body b : v.exempt) ex << bodyShort(b);
        if (!v.good) {
            res = dash;
            rc = col.dim;
        } else if (v.blocked()) {
            QStringList by;
            for (Body b : v.by) by << bodyShort(b);
            res = QStringLiteral("blocked by ") + by.join(' ');
            rc = col.bad;
        } else {
            res = QStringLiteral("good result");
            rc = col.good;
        }
        if (v.good && !ex.isEmpty()) res += QStringLiteral(" (%1 exempt)").arg(ex.join(' '));
        t->setItem(r, 5, cell(res, false, rc, v.good));
    }
    fitColumns(t, { 5 });
}

// ---------------------------------------------------------------------------
// Planetary hours (Transits)

double MainWindow::hoursOffsetAt(double jdUt) const
{
    if (!m_hrSet) return profileOffsetAt(jdUt);   // the birth place, in the chart's own time zone
    if (m_hrTz.isEmpty() || !geo::tzdbReady()) return std::round(m_hrLon / 15.0);   // no zone: mean solar hours
    double off = std::round(m_hrLon / 15.0);
    for (int i = 0; i < 3; ++i) {   // the local time depends on the offset being looked for
        int y, m, d;
        double h;
        revJulian(jdUt + off / 24.0, y, m, d, h);
        const QDate date(y, m, d);
        if (!date.isValid()) break;
        const int secs = std::clamp(static_cast<int>(h * 3600.0), 0, 86399);
        const geo::TzResult r = geo::offsetAt(m_hrTz, date, QTime(0, 0).addSecs(secs));
        if (!r.ok || std::fabs(r.offsetHours - off) < 1e-9) break;
        off = r.offsetHours;
    }
    return off;
}

void MainWindow::fillHours()
{
    if (!m_hoursTable) return;
    QTableWidget* t = m_hoursTable;
    t->clearContents();
    t->setRowCount(0);
    if (mode() != Transits) return;
    const auto& col = theme::colors();
    const Profile& p = doc().profile;
    const double lat = m_hrSet ? m_hrLat : p.latitude, lon = m_hrSet ? m_hrLon : p.longitude;
    const QString place = m_hrSet ? m_hrPlace : (p.place.isEmpty() ? QStringLiteral("birth place") : p.place + QStringLiteral(" (birth place)"));
    const double jd = transitJd();
    const PlanetaryDay day = planetaryDay(jd, lat, lon, hoursOffsetAt(jd));
    auto hm = [this](double j) {
        int y, mo, d;
        double h;
        revJulian(j + hoursOffsetAt(j) / 24.0, y, mo, d, h);
        int mins = static_cast<int>(std::floor(h * 60.0 + 0.5));
        if (mins >= 1440) mins = 1439;
        return datefmt::time(mins / 60, mins % 60);
    };
    if (!day.ok) {
        m_hoursCaption->setText(place + QString::fromUtf8(" · ") + day.error);
        return;
    }
    const int now = day.indexAt(jd);
    const QString word = m_sidereal ? QStringLiteral("hora") : QStringLiteral("hour");
    QString cap = weekdayName(day.weekday) + QString::fromUtf8(" · day of ") + bodyName(day.dayRuler)
                  + QString::fromUtf8(" · sunrise ") + hm(day.sunrise) + QString::fromUtf8(" · sunset ") + hm(day.sunset)
                  + QString::fromUtf8("\n") + place + " (UTC" + geo::formatOffset(hoursOffsetAt(jd)) + ")";
    if (now >= 0)
        cap += QString::fromUtf8(" · at the Transit time: %1 of %2, until %3").arg(word, bodyName(day.hours[now].ruler), hm(day.hours[now].endJd));
    m_hoursCaption->setText(cap);
    QFont gf = theme::uiFont(11.5, true);
    gf.setFamilies({ QStringLiteral("Segoe UI Symbol"), gf.family() });
    for (int i = 0; i < static_cast<int>(day.hours.size()); ++i) {
        const PlanetaryHour& h = day.hours[i];
        const bool cur = i == now;
        const int r = t->rowCount();
        t->insertRow(r);
        t->setItem(r, 0, cell(h.number == 1 ? (h.day ? QStringLiteral("Day") : QStringLiteral("Night")) : QString(), false, col.dim, true));
        t->setItem(r, 1, cell(QString::number(h.number), true, col.dim));
        auto* ru = cell((m_sidereal ? QString() : bodyGlyph(h.ruler) + QChar(0xFE0E) + " ") + bodyName(h.ruler), false, QColor(), cur);
        if (!m_sidereal) ru->setFont(gf);
        t->setItem(r, 2, ru);
        t->setItem(r, 3, cell(hm(h.startJd), true));
        t->setItem(r, 4, cell(hm(h.endJd), true));
        if (cur)
            for (int k = 0; k < t->columnCount(); ++k) {
                t->item(r, k)->setBackground(col.accentBg);
                if (k > 0) t->item(r, k)->setForeground(col.accent);
            }
    }
    fitColumns(t, { 2 });
    if (now >= 0) t->scrollToItem(t->item(now, 0), QAbstractItemView::PositionAtCenter);
}

void MainWindow::chooseHoursPlace()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Place for planetary hours");
    auto* v = new QVBoxLayout(&dlg);
    auto* info = new QLabel(QStringLiteral("Hours are counted from sunrise and sunset where you are. Search a town "
                                           "(only the typed name is sent to the Open-Meteo place search)."));
    info->setWordWrap(true);
    v->addWidget(info);
    auto* row = new QHBoxLayout;
    auto* edit = new QLineEdit(m_hrSet ? m_hrPlace.section(',', 0, 0) : QString());
    edit->setPlaceholderText("Town or city");
    auto* go = new QPushButton("Search");
    row->addWidget(edit, 1);
    row->addWidget(go);
    v->addLayout(row);
    auto* status = new QLabel;
    status->setProperty("role", "faint");
    v->addWidget(status);
    auto* list = new QListWidget;
    list->setMinimumSize(420, 200);
    v->addWidget(list, 1);
    auto* buttons = new QDialogButtonBox;
    QPushButton* birth = buttons->addButton("Use the chart's birth place", QDialogButtonBox::ResetRole);
    QPushButton* ok = buttons->addButton("Use this place", QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    ok->setEnabled(false);
    v->addWidget(buttons);

    auto* geocoder = new geo::Geocoder(&dlg);
    QList<geo::Place> found;
    auto search = [&] {
        const QString q = edit->text().trimmed();
        if (q.size() < 2) return;
        status->setText(QString::fromUtf8("Searching…"));
        geocoder->search(q);
    };
    connect(go, &QPushButton::clicked, &dlg, search);
    connect(edit, &QLineEdit::returnPressed, &dlg, search);
    connect(geocoder, &geo::Geocoder::finished, &dlg, [&](const QString&, const QList<geo::Place>& places) {
        found = places;
        list->clear();
        for (const geo::Place& pl : places)
            list->addItem(pl.label() + QStringLiteral("   %1, %2").arg(pl.latitude, 0, 'f', 2).arg(pl.longitude, 0, 'f', 2));
        status->setText(places.isEmpty() ? QStringLiteral("No place found.") : QString());
        if (!places.isEmpty()) list->setCurrentRow(0);
    });
    connect(geocoder, &geo::Geocoder::failed, &dlg, [&](const QString&, const QString& err) { status->setText("Search failed: " + err); });
    connect(list, &QListWidget::currentRowChanged, &dlg, [&](int r) { ok->setEnabled(r >= 0 && r < found.size()); });
    connect(list, &QListWidget::itemDoubleClicked, &dlg, [&] { if (ok->isEnabled()) dlg.accept(); });
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    bool useBirth = false;
    connect(birth, &QPushButton::clicked, &dlg, [&] { useBirth = true; dlg.accept(); });
    if (dlg.exec() != QDialog::Accepted) return;
    if (useBirth) {
        m_hrSet = false;
    } else {
        const int r = list->currentRow();
        if (r < 0 || r >= found.size()) return;
        const geo::Place& pl = found[r];
        m_hrSet = true;
        m_hrPlace = pl.label();
        m_hrTz = pl.timezone;
        m_hrLat = pl.latitude;
        m_hrLon = pl.longitude;
    }
    saveSettings();
    fillHours();
}

// ---------------------------------------------------------------------------
// Vedic Transits: the top table lists the transiting planets

void MainWindow::fillTransitPositions()
{
    const Chart& c = m_natal;
    const Chart& tr = m_transit;
    const auto& col = theme::colors();
    QTableWidget* t = m_posTable;
    t->clearContents();
    t->setColumnCount(9);
    t->setHorizontalHeaderLabels({ "PL", "LONG", "NAKSHATRA", "P", "H", "MO", "TARA", "GOCHARA", "DIG" });
    t->horizontalHeaderItem(0)->setToolTip("Transiting planet (R = retrograde)");
    t->horizontalHeaderItem(3)->setToolTip("Pada (quarter of the nakshatra)");
    t->horizontalHeaderItem(4)->setToolTip("House from the natal ascendant sign");
    t->horizontalHeaderItem(5)->setToolTip("House from the natal Moon sign (Chandra lagna), as Gochara counts");
    t->horizontalHeaderItem(6)->setToolTip("Tara bala: nakshatra counted from the Janma (natal Moon) nakshatra.\n"
                                           "Good: Sampat 2, Kshema 4, Sadhana 6, Mitra 8, Parama Mitra 9. Bad: Vipat 3, Pratyak 5, Naidhana 7.");
    t->horizontalHeaderItem(7)->setToolTip("Gochara vedha (Phaladeepika): good house from the Moon, and whether a planet in the vedha house blocks it.\n"
                                           "Details in the Vedha tab.");
    t->horizontalHeaderItem(8)->setToolTip("Dignity in transit: Ex exalted, MT moolatrikona, Own own sign, Deb debilitated");
    const int ascSign = static_cast<int>(c.siderealLon(c.asc) / 30.0);
    const double natalMoonSid = c.siderealLon(c.get(Body::Moon).lon);
    const int moonSign = static_cast<int>(natalMoonSid / 30.0);
    const int janma = nakshatraOf(natalMoonSid).index;
    std::map<int, GocharaVedha> vedha;
    for (const GocharaVedha& v : gocharaVedha(tr, moonSign)) vedha[static_cast<int>(v.body)] = v;
    const QString dash = QString::fromUtf8("—");

    std::vector<const BodyPos*> bodies;
    for (const BodyPos& b : tr.bodies)
        if (includeOuter() || !isOuter(b.body)) bodies.push_back(&b);
    t->setRowCount(static_cast<int>(bodies.size()));
    int row = 0;
    for (const BodyPos* b : bodies) {
        const double sid = tr.siderealLon(b->lon);
        const NakshatraInfo n = nakshatraOf(sid);
        const int sign = static_cast<int>(sid / 30.0);
        const QString deg = formatDeg(sid - sign * 30.0);
        const bool retro = b->retro() && !isNode(b->body);
        t->setItem(row, 0, cell(bodyShort(b->body) + (retro ? QStringLiteral(" R") : QString()), false, col.transit, true));
        t->setItem(row, 1, cell(signShort(sign) + (deg.size() < 6 ? "  " : " ") + deg, true));
        t->setItem(row, 2, cell(compactNakshatra(nakshatraName(n.index))));
        t->setItem(row, 3, cell(QString::number(n.pada), true));
        t->setItem(row, 4, cell(QString::number((sign - ascSign + 12) % 12 + 1), true));
        t->setItem(row, 5, cell(QString::number((sign - moonSign + 12) % 12 + 1), true));
        if (isOuter(b->body)) {   // Uranus, Neptune, Pluto: not part of Tara or Gochara
            t->setItem(row, 6, cell(dash, false, col.dim));
            t->setItem(row, 7, cell(dash, false, col.dim));
        } else {
            const int tara = taraOf(janma, n.index);
            const int q = taraQuality(tara);
            t->setItem(row, 6, cell(tara == 9 ? QStringLiteral("P.Mitra") : taraName(tara), false, q > 0 ? col.good : q < 0 ? col.bad : col.dim));
            t->item(row, 6)->setToolTip(QStringLiteral("%1 (%2 from the Janma nakshatra)").arg(taraName(tara)).arg(tara));
            const GocharaVedha& v = vedha[static_cast<int>(b->body)];
            QStringList by;
            for (Body o : v.by) by << bodyShort(o);
            t->setItem(row, 7, cell(!v.good ? dash : v.blocked() ? QStringLiteral("vedha ") + by.join(' ') : QStringLiteral("good"),
                                    false, !v.good ? col.dim : v.blocked() ? col.bad : col.good, v.good));
        }
        const Dignity dg = dignityOf(b->body, sid);
        t->setItem(row, 8, cell(dignityShort(dg), false, dg == Dignity::Debilitated ? col.bad : col.good, true));
        const QString tip = QStringLiteral("%1 (transit) %2°").arg(bodyName(b->body)).arg(sid, 0, 'f', 4);
        for (int k = 0; k < 9; ++k)
            if (t->item(row, k)->toolTip().isEmpty()) t->item(row, k)->setToolTip(tip);
        t->item(row, 0)->setData(Qt::UserRole, static_cast<int>(b->body));
        ++row;
    }
    fitColumns(t, { 2 });
    fitHeight(t);
}

// ---------------------------------------------------------------------------
// Firdaria (Western)

void MainWindow::fillFirdaria()
{
    if (!m_firTree || m_sidereal) return;
    const auto& col = theme::colors();
    auto off = [this](double jd) { return profileOffsetAt(jd); };
    const Chart& c = m_natal;
    // day chart: the Sun above the horizon (as the SECT field in the header)
    const bool day = normDeg(c.get(Body::Sun).lon - normDeg(c.asc + 180)) < 180;
    const std::vector<Firdar> fs = firdaria(c.jdUt, day, 100.0);
    const double ref = transitJd();
    const int fi = firdarAt(fs, ref);
    const int si = fi >= 0 ? firdarSubAt(fs[fi], ref) : -1;
    auto name = [](Body b) {
        return b == Body::Rahu ? QStringLiteral("North Node") : b == Body::Ketu ? QStringLiteral("South Node") : bodyName(b);
    };
    auto shortN = [](Body b) { return shortName(b, true); };
    auto age = [&](double jd) { return QString::number((jd - c.jdUt) / kFirdarYearDays, 'f', 1); };
    m_firCaption->setText(QStringLiteral("%1 chart · Abu Ma'shar's order%2 · running periods at the Transit time")
                              .arg(day ? QStringLiteral("Day") : QStringLiteral("Night"),
                                   day ? QString() : QStringLiteral(" (nodes after Mars)")));

    // running firdar and sub-period, with progress
    m_firNow->clearContents();
    m_firNow->setRowCount(2);
    const QString dash = QString::fromUtf8("—");
    auto nowRow = [&](int r, const QString& lvl, bool has, Body lord, double a, double b) {
        m_firNow->setItem(r, 0, cell(lvl, false, col.faint, true));
        if (!has) {
            m_firNow->setItem(r, 1, cell(dash, false, col.dim));
            return;
        }
        m_firNow->setItem(r, 1, cell(name(lord), false, col.accent, true));
        m_firNow->setItem(r, 2, cell(datefmt::jd(a, off(a), false, datefmt::Width::Compact), true));
        m_firNow->setItem(r, 3, cell(datefmt::jd(b, off(b), false, datefmt::Width::Compact), true));
        m_firNow->setItem(r, 4, cell(QString::number((ref - a) / (b - a) * 100.0, 'f', 0) + "%", true, col.dim));
    };
    nowRow(0, "Firdar", fi >= 0, fi >= 0 ? fs[fi].lord : Body::Sun, fi >= 0 ? fs[fi].startJd : 0, fi >= 0 ? fs[fi].endJd : 0);
    if (fi >= 0 && fs[fi].subs.empty()) {   // nodal firdar: no sub-periods
        m_firNow->setItem(1, 0, cell("Sub", false, col.faint, true));
        m_firNow->setItem(1, 1, cell(QStringLiteral("none (nodal firdar)"), false, col.dim));
    } else {
        nowRow(1, "Sub", si >= 0, si >= 0 ? fs[fi].subs[si].lord : Body::Sun, si >= 0 ? fs[fi].subs[si].startJd : 0,
               si >= 0 ? fs[fi].subs[si].endJd : 0);
    }
    fitColumns(m_firNow, { 2, 3 });
    fitHeight(m_firNow);

    // all periods; the running firdar is expanded
    m_firTree->clear();
    QTreeWidgetItem* scrollTo = nullptr;
    auto make = [&](const QString& label, double a, double b, bool current) {
        auto* it = new QTreeWidgetItem({ label, datefmt::jd(a, off(a), false, datefmt::Width::Compact),
                                         datefmt::jd(b, off(b), false, datefmt::Width::Compact), age(a) });
        for (int k = 1; k < 4; ++k) it->setFont(k, theme::monoFont(11.5));
        if (current) {
            for (int k = 0; k < 4; ++k) {
                it->setFont(k, k == 0 ? theme::uiFont(11.5, true) : theme::monoFont(11.5, true));
                it->setBackground(k, col.accentBg);
            }
            it->setForeground(0, col.accent);
        }
        return it;
    };
    for (int i = 0; i < static_cast<int>(fs.size()); ++i) {
        const Firdar& f = fs[i];
        QString label = name(f.lord) + QStringLiteral("  ·  %1 y").arg(f.years, 0, 'f', 0);
        if (f.cycle > 0) label += QStringLiteral("  (2nd cycle)");
        auto* top = make(label, f.startJd, f.endJd, i == fi);
        for (int j = 0; j < static_cast<int>(f.subs.size()); ++j) {
            const FirdarSub& sub = f.subs[j];
            auto* ch = make(shortN(f.lord) + " / " + name(sub.lord), sub.startJd, sub.endJd, i == fi && j == si);
            top->addChild(ch);
            if (i == fi && j == si) scrollTo = ch;
        }
        m_firTree->addTopLevelItem(top);
        if (i == fi) {
            top->setExpanded(true);
            if (!scrollTo) scrollTo = top;
        }
    }
    for (int k = 0; k < 4; ++k) m_firTree->resizeColumnToContents(k);
    m_firTree->setColumnWidth(0, m_firTree->columnWidth(0) + 24);
    if (scrollTo) m_firTree->scrollToItem(scrollTo, QAbstractItemView::PositionAtCenter);
}
