#include "ChartDataDialog.h"

#include "DateFormat.h"
#include "Theme.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QCompleter>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QStandardItemModel>
#include <QTimeEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QLabel* fieldLabel(const QString& text)
{
    auto* l = new QLabel(text);
    l->setProperty("role", "faint");
    l->setFont(theme::uiFont(11));
    return l;
}

QWidget* field(const QString& label, QWidget* w)
{
    auto* box = new QWidget;
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(3);
    v->addWidget(fieldLabel(label));
    v->addWidget(w);
    return box;
}

QString listText(const Profile& p)
{
    QString place = p.place.section(',', 0, 0).trimmed();
    return p.name + "\n" + datefmt::dateTime(p.localTime, false, datefmt::Width::Compact) + (place.isEmpty() ? QString() : " · " + place);
}

} // namespace

Profile ChartDataDialog::defaultProfile()
{
    Profile p;
    QDateTime now = QDateTime::currentDateTimeUtc();
    p.localTime = QDateTime(now.date(), QTime(now.time().hour(), now.time().minute()));
    p.place = "Greenwich, United Kingdom";
    p.latitude = 51.4779;
    p.longitude = -0.0015;
    p.timezone = "Europe/London";
    p.tzAuto = true;
    geo::TzResult tz = geo::offsetAt(p.timezone, p.localTime.date(), p.localTime.time());
    p.utcOffset = tz.ok ? tz.offsetHours : 0;
    return p;
}

ChartDataDialog::ChartDataDialog(ProfileStore& store, Mode mode, const Profile& current, const QString& storedName,
                                 QWidget* parent)
    : QDialog(parent), m_store(store), m_mode(mode)
{
    setWindowTitle(mode == Mode::New ? "New chart" : mode == Mode::Open ? "Open chart" : "Chart data");
    buildUi();

    m_loading = true;
    if (mode == Mode::New) {
        loadForm(defaultProfile());
        m_name->clear();
        refreshList();
    } else {
        loadForm(current);
        m_loadedName = storedName;
        refreshList(storedName);
    }
    m_loading = false;

    if (mode == Mode::Open) m_search->setFocus();
    else m_name->setFocus();
    resize(800, 470);
}

void ChartDataDialog::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* body = new QHBoxLayout;
    body->setSpacing(0);
    root->addLayout(body, 1);

    // ---- saved charts
    auto* left = new QWidget;
    left->setObjectName("controls");
    left->setFixedWidth(250);
    auto* lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(0);
    auto* searchBox = new QWidget;
    auto* sb = new QHBoxLayout(searchBox);
    sb->setContentsMargins(8, 8, 8, 8);
    m_search = new QLineEdit;
    m_search->setPlaceholderText("Search name, place, tag");
    m_search->setClearButtonEnabled(true);
    sb->addWidget(m_search);
    lv->addWidget(searchBox);
    m_list = new QListWidget;
    m_list->setObjectName("chartList");
    m_list->setFrameShape(QFrame::NoFrame);
    lv->addWidget(m_list, 1);
    auto* lb = new QHBoxLayout;
    lb->setContentsMargins(8, 8, 8, 8);
    lb->setSpacing(6);
    m_delete = new QPushButton("Delete");
    auto* imp = new QPushButton("Import…");
    auto* exp = new QPushButton("Export…");
    m_delete->setToolTip("Delete the selected saved chart");
    imp->setToolTip("Add charts from a DracoVed profiles file (same name = replaced)");
    exp->setToolTip("Save all charts to a file (backup or another computer)");
    lb->addWidget(m_delete);
    lb->addWidget(imp);
    lb->addWidget(exp);
    lv->addLayout(lb);
    body->addWidget(left);

    auto* sep = new QFrame;
    sep->setFixedWidth(1);
    sep->setStyleSheet("background: " + theme::colors().line.name());
    body->addWidget(sep);

    // ---- form
    auto* form = new QWidget;
    auto* g = new QGridLayout(form);
    g->setContentsMargins(12, 12, 12, 12);
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(10);

    m_name = new QLineEdit;
    m_name->setPlaceholderText("Chart name");
    m_date = new QDateEdit;
    m_date->setLocale(QLocale::c());   // English month names, like the rest of the app
    m_date->setDisplayFormat(datefmt::editFormat(false));
    m_date->setDateRange(QDate(-3000, 1, 1), QDate(3000, 12, 31));
    m_date->setCalendarPopup(true);
    m_date->setFont(theme::monoFont(12));
    m_time = new QTimeEdit;
    m_time->setDisplayFormat("HH:mm:ss");
    m_time->setFont(theme::monoFont(12));
    m_place = new QLineEdit;
    m_place->setPlaceholderText("Type a city to search, e.g. Dhaka  or  Paris, Texas");
    m_place->setClearButtonEnabled(true);
    m_geoStatus = new QLabel;
    m_geoStatus->setWordWrap(true);
    m_geoStatus->setFont(theme::uiFont(11));
    m_geoStatus->setVisible(false);
    m_lat = new QDoubleSpinBox;
    m_lat->setRange(-89.9999, 89.9999);
    m_lat->setDecimals(4);
    m_lat->setSuffix("°");
    m_lat->setFont(theme::monoFont(12));
    m_lat->setToolTip("Latitude in decimal degrees. North positive, South negative.");
    m_lon = new QDoubleSpinBox;
    m_lon->setRange(-180, 180);
    m_lon->setDecimals(4);
    m_lon->setSuffix("°");
    m_lon->setFont(theme::monoFont(12));
    m_lon->setToolTip("Longitude in decimal degrees. East positive, West negative.");
    m_offset = new QDoubleSpinBox;
    m_offset->setRange(-14, 14);
    m_offset->setSingleStep(0.25);
    m_offset->setDecimals(2);
    m_offset->setPrefix("UTC ");
    m_offset->setFont(theme::monoFont(12));
    m_offset->setToolTip("Offset from UTC at birth in hours, including daylight saving.\n"
                         "Filled in automatically when Auto is on. Typing a value switches Auto off.");
    m_tzAuto = new QCheckBox("Auto");
    m_tzAuto->setToolTip("Work out the offset from the place's time zone and the birth date\n"
                         "(IANA database: historical daylight saving and war time included).");
    m_tzLabel = new QLabel;
    m_tzLabel->setWordWrap(true);
    m_tzLabel->setTextFormat(Qt::RichText);
    m_tzLabel->setFont(theme::uiFont(11));
    m_tags = new QLineEdit;
    m_tags->setPlaceholderText("self, family, client");
    m_notes = new QPlainTextEdit;
    m_notes->setPlaceholderText("Source of birth time, rectification notes");
    m_notes->setFixedHeight(58);

    auto* tzBox = new QWidget;
    auto* tzRow = new QHBoxLayout(tzBox);
    tzRow->setContentsMargins(0, 0, 0, 0);
    tzRow->setSpacing(6);
    tzRow->addWidget(m_offset, 1);
    tzRow->addWidget(m_tzAuto);

    g->addWidget(field("Name", m_name), 0, 0, 1, 2);
    g->addWidget(field("Date", m_date), 1, 0);
    g->addWidget(field("Time (local clock)", m_time), 1, 1);
    g->addWidget(field("Place", m_place), 2, 0, 1, 2);
    g->addWidget(m_geoStatus, 3, 0, 1, 2);
    g->addWidget(field("Latitude (N+)", m_lat), 4, 0);
    g->addWidget(field("Longitude (E+)", m_lon), 4, 1);
    g->addWidget(field("Time zone", tzBox), 5, 0);
    g->addWidget(field("Tags", m_tags), 5, 1);
    g->addWidget(m_tzLabel, 6, 0, 1, 2);
    g->addWidget(field("Notes", m_notes), 7, 0, 1, 2);
    g->setRowStretch(8, 1);
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);
    body->addWidget(form, 1);

    // ---- footer
    auto* foot = new QWidget;
    foot->setObjectName("panelHeader");
    foot->setStyleSheet("QWidget#panelHeader { border-top: 1px solid " + theme::colors().line.name() + "; border-bottom: none; }");
    auto* fh = new QHBoxLayout(foot);
    fh->setContentsMargins(12, 9, 12, 9);
    fh->setSpacing(6);
    auto* hint = new QLabel(m_mode == Mode::Open ? "Double-click a chart to open it in a new tab"
                                                 : "Zone and daylight saving are resolved from place and date");
    hint->setProperty("role", "faint");
    hint->setFont(theme::uiFont(11));
    fh->addWidget(hint);
    fh->addStretch();
    auto* cancel = new QPushButton("Cancel");
    fh->addWidget(cancel);
    QPushButton* saveNew = nullptr;
    if (m_mode == Mode::Edit) {
        saveNew = new QPushButton("Save as new");
        saveNew->setToolTip("Keep the current chart and open these details as another chart (Ctrl+Shift+S)");
        fh->addWidget(saveNew);
    }
    auto* ok = new QPushButton(m_mode == Mode::New ? "Create" : m_mode == Mode::Open ? "Open" : "Save");
    ok->setProperty("primary", true);
    ok->setDefault(true);
    fh->addWidget(ok);
    root->addWidget(foot);

    // ---- behaviour
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, [this] {
        finish(m_mode == Mode::Open ? Action::Open : Action::Apply);
    });
    if (saveNew) connect(saveNew, &QPushButton::clicked, this, [this] { finish(Action::SaveAsNew); });

    connect(m_search, &QLineEdit::textChanged, this, &ChartDataDialog::filterList);
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* it) {
        m_delete->setEnabled(it != nullptr);
        if (m_loading || !it) return;
        int i = m_store.indexOf(it->data(Qt::UserRole).toString());
        if (i < 0) return;
        m_loading = true;
        loadForm(m_store.profiles()[i]);
        m_loadedName = m_store.profiles()[i].name;
        m_loading = false;
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        m_picked = it->data(Qt::UserRole).toString();
        m_action = Action::Open;
        accept();
    });
    connect(m_delete, &QPushButton::clicked, this, &ChartDataDialog::deleteSelected);
    connect(imp, &QPushButton::clicked, this, &ChartDataDialog::importCharts);
    connect(exp, &QPushButton::clicked, this, &ChartDataDialog::exportCharts);

    // place search: debounced, results in a popup under the field
    m_geocoder = new geo::Geocoder(this);
    m_geoTimer = new QTimer(this);
    m_geoTimer->setSingleShot(true);
    m_geoTimer->setInterval(450);
    m_placeModel = new QStandardItemModel(this);
    m_placeCompleter = new QCompleter(m_placeModel, this);
    m_placeCompleter->setWidget(m_place);
    m_placeCompleter->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    m_placeCompleter->setMaxVisibleItems(10);

    connect(m_place, &QLineEdit::textEdited, this, [this](const QString& t) {
        if (t.trimmed().size() >= 2) m_geoTimer->start();
        else { m_geoTimer->stop(); m_geoStatus->setVisible(false); }
    });
    connect(m_place, &QLineEdit::returnPressed, this, [this] {
        if (m_placeCompleter->popup()->isVisible()) return;
        m_geoTimer->stop();
        m_geocoder->search(m_place->text());
    });
    connect(m_geoTimer, &QTimer::timeout, this, [this] {
        m_geoStatus->setText("Searching…");
        m_geoStatus->setVisible(true);
        m_geocoder->search(m_place->text());
    });
    connect(m_geocoder, &geo::Geocoder::finished, this, &ChartDataDialog::placeSearchFinished);
    connect(m_geocoder, &geo::Geocoder::failed, this, &ChartDataDialog::placeSearchFailed);
    connect(m_placeCompleter, QOverload<const QModelIndex&>::of(&QCompleter::activated), this,
            [this](const QModelIndex& idx) {
                int i = idx.data(Qt::UserRole).toInt();
                if (i >= 0 && i < m_places.size()) applyPlace(m_places[i]);
            });

    connect(m_date, &QDateEdit::dateChanged, this, [this] { if (!m_loading) updateOffsetFromZone(); });
    connect(m_time, &QTimeEdit::timeChanged, this, [this] { if (!m_loading) updateOffsetFromZone(); });
    connect(m_offset, &QDoubleSpinBox::valueChanged, this, [this] {
        if (m_loading || m_settingOffset) return;
        if (m_tzAuto->isChecked()) {   // user typed an offset: respect it
            m_loading = true;
            m_tzAuto->setChecked(false);
            m_loading = false;
        }
        updateTzLabel();
    });
    connect(m_tzAuto, &QCheckBox::toggled, this, [this] { if (!m_loading) updateOffsetFromZone(); });
}

void ChartDataDialog::refreshList(const QString& select)
{
    const bool was = m_loading;
    m_loading = true;
    m_list->clear();
    for (const Profile& p : m_store.profiles()) {
        auto* it = new QListWidgetItem(listText(p));
        it->setData(Qt::UserRole, p.name);
        it->setToolTip(p.tags.isEmpty() ? p.place : p.place + "\nTags: " + p.tags);
        m_list->addItem(it);
        if (!select.isEmpty() && p.name.compare(select, Qt::CaseInsensitive) == 0)
            m_list->setCurrentItem(it);
    }
    m_delete->setEnabled(m_list->currentItem() != nullptr);
    filterList(m_search->text());
    m_loading = was;
}

void ChartDataDialog::filterList(const QString& text)
{
    const QString q = text.trimmed();
    for (int i = 0; i < m_list->count(); ++i) {
        auto* it = m_list->item(i);
        int pi = m_store.indexOf(it->data(Qt::UserRole).toString());
        bool show = true;
        if (!q.isEmpty() && pi >= 0) {
            const Profile& p = m_store.profiles()[pi];
            show = p.name.contains(q, Qt::CaseInsensitive) || p.place.contains(q, Qt::CaseInsensitive)
                || p.tags.contains(q, Qt::CaseInsensitive) || p.localTime.toString("yyyy-MM-dd").contains(q)
                || datefmt::date(p.localTime.date()).contains(q, Qt::CaseInsensitive);
        }
        it->setHidden(!show);
    }
}

void ChartDataDialog::loadForm(const Profile& p)
{
    m_name->setText(p.name);
    m_date->setDate(p.localTime.date());
    m_time->setTime(p.localTime.time());
    m_place->setText(p.place);
    m_geoStatus->setVisible(false);
    m_lat->setValue(p.latitude);
    m_lon->setValue(p.longitude);
    m_tags->setText(p.tags);
    m_notes->setPlainText(p.notes);
    m_tzId = p.timezone;
    m_tzAuto->setEnabled(!m_tzId.isEmpty());
    m_tzAuto->setChecked(p.tzAuto && !m_tzId.isEmpty());
    m_settingOffset = true;
    m_offset->setValue(p.utcOffset);
    m_settingOffset = false;
    updateOffsetFromZone();
}

Profile ChartDataDialog::profile() const
{
    Profile p;
    p.name = m_name->text().trimmed();
    p.localTime = QDateTime(m_date->date(), m_time->time());
    p.utcOffset = m_offset->value();
    p.timezone = m_tzId;
    p.tzAuto = m_tzAuto->isChecked();
    p.place = m_place->text().trimmed();
    p.latitude = m_lat->value();
    p.longitude = m_lon->value();
    p.tags = m_tags->text().trimmed();
    p.notes = m_notes->toPlainText().trimmed();
    return p;
}

void ChartDataDialog::finish(Action a)
{
    if (a == Action::Open) {
        auto* it = m_list->currentItem();
        if (!it || it->isHidden()) {
            QMessageBox::information(this, "Open chart", "Pick a saved chart from the list.");
            return;
        }
        m_picked = it->data(Qt::UserRole).toString();
    }
    if (a == Action::SaveAsNew && m_name->text().trimmed().isEmpty()) {
        QMessageBox::information(this, "Save as new", "Give the new chart a name.");
        m_name->setFocus();
        return;
    }
    m_action = a;
    accept();
}

void ChartDataDialog::deleteSelected()
{
    auto* it = m_list->currentItem();
    if (!it) return;
    const QString name = it->data(Qt::UserRole).toString();
    if (QMessageBox::question(this, "Delete chart", "Delete the saved chart \"" + name + "\"?\n"
                              "Open tabs keep their data until closed.") != QMessageBox::Yes)
        return;
    m_store.remove(name);
    if (!m_store.save())
        QMessageBox::warning(this, "Delete chart", "Could not write " + m_store.filePath());
    refreshList();
}

void ChartDataDialog::importCharts()
{
    QString path = QFileDialog::getOpenFileName(this, "Import charts", {}, "DracoVed charts (*.json);;All files (*)");
    if (path.isEmpty()) return;
    int n = m_store.importFrom(path);
    if (n < 0) {
        QMessageBox::warning(this, "Import charts", "That file is not a DracoVed charts file.");
        return;
    }
    if (!m_store.save())
        QMessageBox::warning(this, "Import charts", "Could not write " + m_store.filePath());
    refreshList();
    QMessageBox::information(this, "Import charts", QString("Imported %1 chart(s).").arg(n));
}

void ChartDataDialog::exportCharts()
{
    QString path = QFileDialog::getSaveFileName(this, "Export charts", "dracoved-charts.json", "DracoVed charts (*.json)");
    if (path.isEmpty()) return;
    if (!m_store.exportTo(path))
        QMessageBox::warning(this, "Export charts", "Could not write " + path);
}

// ---------------------------------------------------------------------------
// place search & time zones

void ChartDataDialog::placeSearchFinished(const QString& query, const QList<geo::Place>& places)
{
    if (query != m_place->text()) return;   // user kept typing; a newer search is coming
    m_places = places;
    m_placeModel->clear();
    if (places.isEmpty()) {
        m_geoStatus->setText("No places found. Try another spelling, or enter latitude, longitude and offset by hand.");
        m_geoStatus->setVisible(true);
        return;
    }
    m_geoStatus->setVisible(false);
    for (int i = 0; i < places.size(); ++i) {
        const geo::Place& p = places[i];
        auto* item = new QStandardItem(QStringLiteral("%1   (%2, %3°, %4°)")
                                           .arg(p.label(), p.timezone)
                                           .arg(p.latitude, 0, 'f', 2)
                                           .arg(p.longitude, 0, 'f', 2));
        item->setData(i, Qt::UserRole);
        m_placeModel->appendRow(item);
    }
    const int w = std::max(m_place->width(), m_placeCompleter->popup()->sizeHintForColumn(0) + 30);
    m_placeCompleter->complete(QRect(0, 0, std::min(w, 640), m_place->height()));
}

void ChartDataDialog::placeSearchFailed(const QString& query, const QString& error)
{
    if (query != m_place->text()) return;
    m_geoStatus->setText("<font color='" + theme::colors().bad.name() + "'>Place search failed ("
                         + error.toHtmlEscaped() + "). Check the internet connection, or enter the details by hand.</font>");
    m_geoStatus->setVisible(true);
}

void ChartDataDialog::applyPlace(const geo::Place& p)
{
    m_loading = true;
    m_place->setText(p.label());
    m_lat->setValue(p.latitude);
    m_lon->setValue(p.longitude);
    m_tzId = p.timezone;
    m_tzAuto->setEnabled(true);
    m_tzAuto->setChecked(true);
    m_geoStatus->setVisible(false);
    m_loading = false;
    updateOffsetFromZone();
}

void ChartDataDialog::updateOffsetFromZone()
{
    m_lastTz = {};
    if (!m_tzId.isEmpty() && m_tzAuto->isChecked()) {
        m_lastTz = geo::offsetAt(m_tzId, m_date->date(), m_time->time());
        if (m_lastTz.ok) {
            m_settingOffset = true;
            m_offset->setValue(m_lastTz.offsetHours);
            m_settingOffset = false;
        }
    }
    updateTzLabel();
}

void ChartDataDialog::updateTzLabel()
{
    const QString bad = theme::colors().bad.name();
    const QString warn = theme::colors().accent.name();
    QString html;
    if (!geo::tzdbReady()) {
        html = "<font color='" + bad + "'>Time-zone database (tzdata folder) not found. Enter the offset by hand.</font>";
    } else if (m_tzId.isEmpty()) {
        html = "Zone unknown. Choose a place, or type the offset.";
    } else if (!m_tzAuto->isChecked()) {
        html = "<b>" + m_tzId.toHtmlEscaped() + "</b>: offset entered by hand";
    } else if (!m_lastTz.ok) {
        html = "<font color='" + bad + "'>" + m_tzId.toHtmlEscaped() + ": " + m_lastTz.error.toHtmlEscaped() + "</font>";
    } else {
        html = QStringLiteral("<b>%1</b> &nbsp;%2 = UTC%3%4")
                   .arg(m_tzId.toHtmlEscaped(), m_lastTz.abbrev.toHtmlEscaped(), geo::formatOffset(m_lastTz.offsetHours),
                        m_lastTz.dst ? " (daylight saving)" : "");
        if (m_lastTz.nonexistent)
            html += "<br><font color='" + warn + "'>This clock time was skipped (clocks went forward). "
                    "Check the birth time; using the pre-change offset.</font>";
        else if (m_lastTz.ambiguous)
            html += "<br><font color='" + warn + "'>This clock time occurred twice (clocks went back). "
                    "Using the first (daylight) one. Untick Auto to set the offset yourself.</font>";
    }
    m_tzLabel->setText(html);
}
