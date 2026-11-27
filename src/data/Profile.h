#pragma once

#include <QDateTime>
#include <QString>
#include <vector>

struct Profile {
    QString name;
    QDateTime localTime;      // civil time at birth place (timespec ignored; offset below is authoritative)
    double utcOffset = 0;     // hours, east positive (e.g. India = +5.5)
    QString timezone;         // IANA id (e.g. "Asia/Kolkata"); empty if unknown
    bool tzAuto = false;      // utcOffset derived from timezone + date (false = typed by hand)
    QString place;
    double latitude = 0;      // north positive
    double longitude = 0;     // east positive
    QString tags;             // comma separated, free text (e.g. "self, family")
    QString notes;            // source of birth time, rectification notes, ...
};

class ProfileStore {
public:
    ProfileStore();

    const std::vector<Profile>& profiles() const { return m_profiles; }
    int indexOf(const QString& name) const;
    void upsert(const Profile& p);     // insert or replace by name
    void remove(const QString& name);

    bool save() const;

    // Import merges charts from another profiles.json (same name = replaced). Returns count or -1.
    int importFrom(const QString& path);
    bool exportTo(const QString& path) const;
    QString filePath() const { return m_path; }

private:
    void load();
    QString m_path;
    std::vector<Profile> m_profiles;
};
