#include "Profile.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

ProfileStore::ProfileStore()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    m_path = dir + "/profiles.json";
    load();
}

int ProfileStore::indexOf(const QString& name) const
{
    for (size_t i = 0; i < m_profiles.size(); ++i)
        if (m_profiles[i].name.compare(name, Qt::CaseInsensitive) == 0)
            return static_cast<int>(i);
    return -1;
}

void ProfileStore::upsert(const Profile& p)
{
    int i = indexOf(p.name);
    if (i >= 0)
        m_profiles[i] = p;
    else
        m_profiles.push_back(p);
    std::sort(m_profiles.begin(), m_profiles.end(), [](const Profile& a, const Profile& b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
}

void ProfileStore::remove(const QString& name)
{
    int i = indexOf(name);
    if (i >= 0)
        m_profiles.erase(m_profiles.begin() + i);
}

static std::vector<Profile> readFile(const QString& path, bool* ok = nullptr)
{
    std::vector<Profile> out;
    QFile f(path);
    if (ok) *ok = false;
    if (!f.open(QIODevice::ReadOnly))
        return out;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isArray())
        return out;
    if (ok) *ok = true;
    const QJsonArray arr = doc.array();
    for (const QJsonValue& v : arr) {
        QJsonObject o = v.toObject();
        Profile p;
        p.name = o["name"].toString();
        p.localTime = QDateTime::fromString(o["localTime"].toString(), Qt::ISODate);
        p.utcOffset = o["utcOffset"].toDouble();
        p.timezone = o["timezone"].toString();
        p.tzAuto = o["tzAuto"].toBool(!p.timezone.isEmpty());
        p.place = o["place"].toString();
        p.latitude = o["latitude"].toDouble();
        p.longitude = o["longitude"].toDouble();
        p.tags = o["tags"].toString();
        p.notes = o["notes"].toString();
        if (!p.name.isEmpty() && p.localTime.isValid())
            out.push_back(p);
    }
    return out;
}

static QByteArray toJson(const std::vector<Profile>& profiles)
{
    QJsonArray arr;
    for (const Profile& p : profiles) {
        QJsonObject o;
        o["name"] = p.name;
        o["localTime"] = p.localTime.toString("yyyy-MM-ddTHH:mm:ss");
        o["utcOffset"] = p.utcOffset;
        o["timezone"] = p.timezone;
        o["tzAuto"] = p.tzAuto;
        o["place"] = p.place;
        o["latitude"] = p.latitude;
        o["longitude"] = p.longitude;
        if (!p.tags.isEmpty()) o["tags"] = p.tags;
        if (!p.notes.isEmpty()) o["notes"] = p.notes;
        arr.append(o);
    }
    return QJsonDocument(arr).toJson();
}

void ProfileStore::load()
{
    m_profiles = readFile(m_path);
}

int ProfileStore::importFrom(const QString& path)
{
    bool ok = false;
    const auto incoming = readFile(path, &ok);
    if (!ok) return -1;
    for (const Profile& p : incoming) upsert(p);
    return static_cast<int>(incoming.size());
}

static bool writeFile(const QString& path, const QByteArray& data)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(data);
    return f.commit();
}

bool ProfileStore::exportTo(const QString& path) const
{
    return writeFile(path, toJson(m_profiles));
}

bool ProfileStore::save() const
{
    return writeFile(m_path, toJson(m_profiles));
}
