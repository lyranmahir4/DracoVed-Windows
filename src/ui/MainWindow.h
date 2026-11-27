#pragma once

#include "astro/Ephemeris.h"
#include "astro/Events.h"
#include "astro/Gochara.h"
#include "astro/Lunations.h"
#include "astro/Progressions.h"
#include "astro/Returns.h"
#include "astro/Vedic.h"
#include "data/Profile.h"
#include "ui/HoverCard.h"

#include <QMainWindow>
#include <unordered_map>
#include <vector>

class QAction;
class QActionGroup;
class QCheckBox;
class QPushButton;
class QComboBox;
class QDateEdit;
class QDateTimeEdit;
class QDoubleSpinBox;
class QLabel;
class QMenu;
class QSpinBox;
class QSplitter;
class QStackedWidget;
class QTabBar;
class QTableWidget;
class QToolButton;
class QTreeWidget;
class IndianChartWidget;
class DashaTimeline;
class GocharaGraph;
class WheelWidget;

// Workbench layout (top to bottom):
//   menu bar (+ Sidereal/Tropical switch) · open-chart tabs · info strip
//   Controls | centre (mode tabs, sub tabs, one chart) | Info (positions + tabs)
//   status bar
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    // For off-screen snapshots (DracoVed.exe --snapshot out.png ...): view options from the command
    // line (--tropical, --sidereal, --mode=N, --info=TabName, --lines=tn,tt, --select=id).
    // Nothing is saved to the settings afterwards.
    void applySnapshotArgs(const QStringList& args);
    // Just before the snapshot is taken: --hoverline=a,b hovers the wheel's aspect line between
    // points a and b (body, 100 + body, 12 Asc, 13 MC). Returns what was hit ("" without the option).
    QString snapshotProbe(const QStringList& args);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    // Centre modes. Which ones are offered depends on the zodiac.
    enum Mode { Natal, Dasha, Transits, Progressions, Returns, Lunations, Gochara };
    // Sub views of the Vedic natal mode.
    enum Varga { D1, D3, D7, D9, D10, D12, MoonChart };
    // Pages of the info panel's bottom stack.
    // (the stack holds the pages in this order)
    enum InfoPage { PageDasha, PageVTransits, PageAspects, PageWTransits, PageCusps, PageHouses, PageEvents, PageReturn, PageLunations,
                    PageVedha, PageHours, PageFirdaria };
    // Modes that draw a second chart over natal (the wheel's outer ring, the blue planets of the
    // Indian chart): transits, progressions, lunations. m_transit holds that chart.
    static bool outerMode(Mode m) { return m == Transits || m == Progressions || m == Lunations; }
    QString outerWord() const;    // "transit", "progressed", "lunation"
    QString outerAbbr() const;    // "tr", "pr", "ln"
    // Orb for aspects between two charts, one value per view: transits (also returns with an
    // overlay and the natal card's transit hits), progressions, lunations. The Orb box edits
    // the value of the view on screen.
    double outerOrb() const;
    double& outerOrbSlot();
    double m_orbTr = 2.0, m_orbPr = 1.0, m_orbLn = 3.0;

    struct Doc {
        Profile profile;
        QString storedName;   // name in the profile store; empty = not saved
    };

    // construction
    void buildMenus();
    QWidget* buildDocBar();
    QWidget* buildInfoStrip();
    QWidget* buildControls();
    QWidget* buildCenter();
    QWidget* buildInfoPanel();
    void buildStatusBar();

    // documents (tabs)
    void openDoc(const Profile& p, const QString& storedName);
    void closeDoc(int index);
    Doc& doc();
    const Doc& doc() const;
    void updateDocTab(int index);
    int findDocByStoredName(const QString& name) const;
    void showChartDialog(int mode);   // ChartDataDialog::Mode
    void saveCurrent();
    bool storeProfile(const Profile& p, const QString& previousName);
    void rebuildWindowMenu();

    // zodiac & modes
    bool sidereal() const { return m_sidereal; }
    void setSidereal(bool on);
    void setMode(Mode m);
    Mode mode() const { return m_sidereal ? m_vMode : m_wMode; }
    void rebuildModeTabs();
    void rebuildInfoTabs();
    void syncControlsToZodiac();
    void resetControls();
    void stepTransit(int direction);
    void transitNow();
    void setDateStyle(int style);
    // returns (solar / lunar)
    void stepReturn(int direction);   // previous / next return
    void returnNow();                 // the return in effect right now
    void returnOnDate(const QDate& d); // the return in effect on that day (chart time zone)
    void setReturnKind(astro::ReturnKind k);
    bool returnsNeeded() const;
    void computeReturn();
    void fillReturnBar();
    void fillReturnPanel();
    double profileOffsetAt(double jdUt) const;
    double natalOrbScale() const;   // natal orb / default 8°
    static int jdToYear(double jdUt, double offsetHours);   // the chart's own time zone at that moment
    QString returnStamp(double jdUt) const;      // "4 January 2026, 14:22 (UTC+06:00)"
    CardData returnCard(int id) const;
    CardData returnTransitCard(int id) const;
    CardData selectedCard() const;
    // Annual profection for the solar return shown (Tropical): natal Asc sign + one sign per year of age.
    struct Profection { int age, sign, house; astro::Body lord; };
    Profection profection() const;          // card of the selected point in the chart on screen
    bool hasOuterRing() const;              // Western wheel shows a second (outer) ring of planets
    const astro::Chart& shownChart() const; // the return chart in Returns mode, else natal
    double transitClockOffset() const;      // this computer's UTC offset at the Transit time   // a transiting planet over the return chart   // datefmt::Style; refreshes every date on screen

    // calculation & display
    astro::Settings currentSettings() const;
    bool includeOuter() const;
    double transitJd() const;
    void recalc();
    void fillInfoStrip();
    void fillCenter();
    void fillPositions();
    void fillDashaPanel();
    void fillTransitTables();
    void fillAspects();
    void fillCusps();
    void fillDashaTree();
    void fillHouses();
    void fillEvents();
    // progressions (Western)
    astro::ProgMethod progMethod() const;
    // lunations: new / full moons and eclipses, cast for the birth place
    bool lunationsNeeded() const;
    bool lunKeep(const astro::Lunation& l) const;          // passes the New / Full / Eclipses filter
    astro::Lunation keptLunation(double jd, int dir) const; // dir < 0: last kept before jd; > 0: first kept at / after jd
    void computeLunation();
    void stepLunation(int direction);
    void lunationNow();
    void fillLunationBar();
    void fillLunationPanel();
    // Vedic Transits: Gochara vedha (Phaladeepika) from the natal Moon sign
    void fillVedha();
    // Vedic Transits: the positions table and the selected-planet card describe the transits
    bool vedicTransitView() const { return m_sidereal && mode() == Transits; }
    void fillTransitPositions();
    // Western: Firdaria (Abu Ma'shar) at the Transit time
    void fillFirdaria();
    int m_selViewSeen = -1;   // view of the last recalc: entering Vedic Transits selects the transiting planet
    // Transits: planetary hours (hora) of the Transit time's day at the hours place
    void fillHours();
    void chooseHoursPlace();
    double hoursOffsetAt(double jdUt) const;   // UTC offset of the hours place
    double lunationMoonLon(double jd) const;               // Moon at the lunation, in the zodiac shown
    QWidget* buildGocharaPage();
    void fillGochara();   // Vedic "Gochara" mode: Moorthy Nirnaya score graph
    // signs aspected (graha drishti) by the selected planet, with labels like "Sa 7"
    std::vector<std::pair<int, QString>> drishtiMarks() const;
    QString drishtiText(int body) const;
    void fillStatus();
    void copyPositions();

    // selection (shared by charts, wheel and tables)
    static constexpr int kAsc = 12;
    static constexpr int kMc = 13;
    void selectBody(int id);
    void refreshSelection();
    void fillSelCard();
    void syncTableSelection(QTableWidget* t);
    CardData natalCard(int id) const;
    CardData transitCard(int body) const;
    CardData vargaCard(int body, int division) const;
    QString housesRuled(int body) const;
    void showShortcuts();

    void loadSettings();
    void saveSettings() const;

    // ---- state
    ProfileStore m_store;
    std::vector<Doc> m_docs;
    bool m_loading = false;
    bool m_sidereal = true;
    Mode m_vMode = Natal;
    Mode m_wMode = Natal;
    Varga m_varga = D1;
    char m_housesSid = 'W';
    char m_housesTrop = 'P';
    bool m_outerSid = false;
    bool m_outerTrop = true;
    int m_infoTabSid = 0;
    int m_infoTabTrop = 0;
    int m_sel = 1;            // selected body (Moon), kAsc or kMc
    bool m_syncSel = false;
    // Western wheel: focus on the selected point's aspects only after the user picked one;
    // otherwise (start, empty click, clicking it again, Esc) every aspect is shown equally.
    bool m_wheelFocus = false;
    bool m_selOuter = false;
    bool m_noSave = false;   // snapshot runs leave the settings alone
    // Western Transits: which aspect lines (and Aspects-tab rows) to show
    QToolButton* m_wheelGear = nullptr;
    QAction* m_actLinesTN = nullptr;   // transit to natal (solid)
    QAction* m_actLinesTT = nullptr;   // transit to transit (dashed)
    QList<QAction*> m_returnActions;   // Chart menu: previous / next / current return (Returns mode only)   // the selection is a planet of the wheel's outer ring (transit / overlay)   // guards table signals while selection/tables are being updated

    astro::Chart m_natal;
    astro::Chart m_transit;
    std::vector<astro::DashaPeriod> m_dashas;
    int m_mdNow = -1, m_adNow = -1, m_pdNow = -1;
    std::vector<astro::DashaPeriod> m_pds;   // pratyantars of the running antardasha
    std::vector<astro::SkyEvent> m_events;   // cached sky events (see fillEvents)
    double m_eventsFrom = 0;
    QString m_eventsKey;
    astro::ReturnKind m_retKind = astro::ReturnKind::Solar;
    double m_retJd = 0;          // moment of the return shown; 0 = pick the one in effect now
    double m_retChartJd = 0;     // moment m_return was computed for
    double m_retNextJd = 0;      // the following return (end of the shown one's period)
    QString m_retDocKey, m_retSetKey;
    astro::Chart m_return;
    std::vector<double> m_retListJd;
    mutable std::unordered_map<long long, double> m_offCache;   // profileOffsetAt by minute
    mutable QString m_offCacheZone;

    // ---- menus / actions
    QAction* m_actSid = nullptr;
    QAction* m_actTrop = nullptr;
    QAction* m_actControls = nullptr;
    QAction* m_actInfo = nullptr;
    QAction* m_actStatus = nullptr;
    QMenu* m_chartMenu = nullptr;
    QMenu* m_windowMenu = nullptr;
    QList<QAction*> m_modeActions;
    QToolButton* m_segSid = nullptr;
    QToolButton* m_segTrop = nullptr;

    // ---- top
    QTabBar* m_docTabs = nullptr;
    QLabel* m_fChart = nullptr;
    QLabel* m_fBorn = nullptr;
    QLabel* m_fZone = nullptr;
    QLabel* m_fPlace = nullptr;
    QLabel* m_fK1 = nullptr;
    QLabel* m_fV1 = nullptr;
    QLabel* m_fK2 = nullptr;
    QLabel* m_fV2 = nullptr;

    // ---- body
    QSplitter* m_split = nullptr;
    QWidget* m_controls = nullptr;
    QWidget* m_infoPanel = nullptr;

    // controls
    QWidget* m_rowAyanamsa = nullptr;
    QComboBox* m_ayanamsa = nullptr;
    QComboBox* m_houses = nullptr;
    QToolButton* m_nodeTrue = nullptr;
    QToolButton* m_nodeMean = nullptr;
    QWidget* m_rowStyle = nullptr;
    QToolButton* m_styleSouth = nullptr;
    QToolButton* m_styleNorth = nullptr;
    QCheckBox* m_chkNak = nullptr;
    QCheckBox* m_chkDeg = nullptr;
    QCheckBox* m_chkOuter = nullptr;
    QComboBox* m_dateStyle = nullptr;
    QList<QAction*> m_dateActions;
    QCheckBox* m_chkAspLines = nullptr;
    QCheckBox* m_chkAspGlyphs = nullptr;   // aspect symbol in the middle of each wheel line
    QCheckBox* m_chkMajorOnly = nullptr;
    // Aspects tab: hide minor aspects (quincunx)
    QWidget* m_timeSection = nullptr;
    QLabel* m_timeCaption = nullptr;
    QDateTimeEdit* m_transitTime = nullptr;
    QComboBox* m_step = nullptr;
    QWidget* m_rowOrb = nullptr;
    QDoubleSpinBox* m_transitOrb = nullptr;
    QDoubleSpinBox* m_natalOrb = nullptr;   // Western natal aspect orb (conjunction/opposition), others scale with it
    QWidget* m_rowNatalOrb = nullptr;
    QWidget* m_rowHouses = nullptr;

    // centre
    QTabBar* m_modeTabs = nullptr;
    QLabel* m_modeHint = nullptr;
    QWidget* m_subBar = nullptr;
    QTabBar* m_subTabs = nullptr;
    QLabel* m_centerTitle = nullptr;
    QLabel* m_centerSub = nullptr;
    QStackedWidget* m_centerStack = nullptr;   // 0 chart, 1 dasha tree
    QStackedWidget* m_chartStack = nullptr;    // 0 indian, 1 wheel
    IndianChartWidget* m_indian = nullptr;
    WheelWidget* m_wheel = nullptr;
    QTreeWidget* m_dashaTree = nullptr;
    DashaTimeline* m_dashaTimeline = nullptr;
    QToolButton* m_trOnly = nullptr;
    QToolButton* m_trOver = nullptr;
    QWidget* m_rowTrView = nullptr;
    QTableWidget* m_houseTable = nullptr;
    QTableWidget* m_eventTable = nullptr;
    QLabel* m_eventCaption = nullptr;
    // returns
    QWidget* m_retBar = nullptr;
    QToolButton* m_retSolar = nullptr;
    QToolButton* m_retLunar = nullptr;
    QLabel* m_retLabel = nullptr;
    QLabel* m_retNowChip = nullptr;
    QDateEdit* m_retDate = nullptr;   // "In effect on": jump to the return running on a date
    // return chart overlay: None | Natal | Transits (the Transit time moment)
    enum RetOverlay { OvNone, OvNatal, OvTransits };
    QToolButton* m_ovNone = nullptr;
    QToolButton* m_ovNatal = nullptr;
    QToolButton* m_ovTransits = nullptr;
    RetOverlay retOverlay() const;
    QLabel* m_retCaption = nullptr;
    QTableWidget* m_retTable = nullptr;
    QTableWidget* m_retList = nullptr;
    // progressions
    QWidget* m_progBar = nullptr;
    QToolButton* m_progSec = nullptr;
    QToolButton* m_progArcBtn = nullptr;
    QLabel* m_progLabel = nullptr;
    double m_progArc = 0;    // solar arc of the progressed chart shown
    double m_progJd = 0;     // the progressed (day-for-a-year) moment
    // lunations
    QWidget* m_lunBar = nullptr;
    QToolButton* m_lunAll = nullptr;
    QToolButton* m_lunNew = nullptr;
    QToolButton* m_lunFull = nullptr;
    QToolButton* m_lunEcl = nullptr;
    QLabel* m_lunLabel = nullptr;
    QLabel* m_lunNowChip = nullptr;
    double m_lunJd = 0;                    // lunation shown; 0 = the latest one now
    astro::Lunation m_lun;                 // the lunation shown
    double m_lunNextJd = 0;                // the next kept one (end of the shown one's period)
    std::vector<astro::Lunation> m_lunList;   // kept lunations around the shown one (info tab)
    QString m_lunKey;                      // what m_lunList was computed for
    QLabel* m_lunCaption = nullptr;
    QTableWidget* m_lunTable = nullptr;
    QLabel* m_vedhaCaption = nullptr;
    QTableWidget* m_vedhaTable = nullptr;
    QLabel* m_hoursCaption = nullptr;
    QPushButton* m_hoursPlaceBtn = nullptr;
    QTableWidget* m_hoursTable = nullptr;
    QLabel* m_firCaption = nullptr;
    QTableWidget* m_firNow = nullptr;
    QTreeWidget* m_firTree = nullptr;
    // place for planetary hours ("where you are"); unset = the chart's birth place
    bool m_hrSet = false;
    QString m_hrPlace, m_hrTz;
    double m_hrLat = 0, m_hrLon = 0;
    // gochara (Moorthy Nirnaya graph)
    GocharaGraph* m_gGraph = nullptr;
    QSpinBox* m_gFrom = nullptr;
    QSpinBox* m_gTo = nullptr;
    std::vector<std::pair<astro::Body, QToolButton*>> m_gPlanets;
    QToolButton* m_gRefMoon = nullptr;
    QToolButton* m_gRefLagna = nullptr;
    QToolButton* m_gLinear = nullptr;
    QToolButton* m_gHalving = nullptr;
    QString m_gKey;                                                      // what m_gCache was computed for
    std::unordered_map<int, std::vector<astro::GocharaIngress>> m_gCache;   // by body

    // info panel
    QLabel* m_selGlyph = nullptr;
    QLabel* m_selName = nullptr;
    QLabel* m_selFull = nullptr;
    QList<QLabel*> m_selKeys;
    QList<QLabel*> m_selVals;
    QList<QWidget*> m_selCells;
    QTableWidget* m_posTable = nullptr;
    QTabBar* m_infoTabs = nullptr;
    QStackedWidget* m_infoStack = nullptr;
    QTableWidget* m_dashaNow = nullptr;
    QTableWidget* m_dashaCols = nullptr;
    QTableWidget* m_vTransitTable = nullptr;
    QTableWidget* m_aspTable = nullptr;
    QTableWidget* m_wTransitTable = nullptr;
    QTableWidget* m_cuspTable = nullptr;

    // status
    QLabel* m_stCalc = nullptr;
    QLabel* m_stJd = nullptr;
};
