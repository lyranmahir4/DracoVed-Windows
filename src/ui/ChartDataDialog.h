#pragma once

#include "data/Profile.h"
#include "geo/Geocoder.h"
#include "geo/TimeZoneDb.h"

#include <QDialog>

class QCheckBox;
class QCompleter;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QStandardItemModel;
class QTimeEdit;
class QTimer;

// Birth data editor plus the saved-charts list (search, delete, import, export).
//   Edit: change the chart of the current tab.   New: blank form.   Open: pick a saved chart.
class ChartDataDialog : public QDialog {
    Q_OBJECT
public:
    enum class Mode { Edit, New, Open };
    enum class Action { None, Apply, SaveAsNew, Open };

    ChartDataDialog(ProfileStore& store, Mode mode, const Profile& current, const QString& storedName,
                    QWidget* parent = nullptr);

    Profile profile() const;
    Action action() const { return m_action; }
    // Name of the saved chart picked in the list (Open), else empty.
    QString pickedName() const { return m_picked; }
    // Saved chart the form was last loaded from (empty = not a saved chart). Saving renames that one.
    QString loadedName() const { return m_loadedName; }

    // A self-consistent placeholder chart: "now" at Greenwich.
    static Profile defaultProfile();

private:
    void buildUi();
    void refreshList(const QString& select = {});
    void filterList(const QString& text);
    void loadForm(const Profile& p);
    void finish(Action a);
    void deleteSelected();
    void importCharts();
    void exportCharts();

    void placeSearchFinished(const QString& query, const QList<geo::Place>& places);
    void placeSearchFailed(const QString& query, const QString& error);
    void applyPlace(const geo::Place& p);
    void updateOffsetFromZone();
    void updateTzLabel();

    ProfileStore& m_store;
    Mode m_mode;
    Action m_action = Action::None;
    QString m_picked;
    QString m_loadedName;
    bool m_loading = false;
    bool m_settingOffset = false;

    QLineEdit* m_search = nullptr;
    QListWidget* m_list = nullptr;
    QPushButton* m_delete = nullptr;

    QLineEdit* m_name = nullptr;
    QDateEdit* m_date = nullptr;
    QTimeEdit* m_time = nullptr;
    QLineEdit* m_place = nullptr;
    QLabel* m_geoStatus = nullptr;
    QDoubleSpinBox* m_lat = nullptr;
    QDoubleSpinBox* m_lon = nullptr;
    QDoubleSpinBox* m_offset = nullptr;
    QCheckBox* m_tzAuto = nullptr;
    QLabel* m_tzLabel = nullptr;
    QLineEdit* m_tags = nullptr;
    QPlainTextEdit* m_notes = nullptr;

    QString m_tzId;
    geo::TzResult m_lastTz;

    geo::Geocoder* m_geocoder = nullptr;
    QTimer* m_geoTimer = nullptr;
    QCompleter* m_placeCompleter = nullptr;
    QStandardItemModel* m_placeModel = nullptr;
    QList<geo::Place> m_places;
};
