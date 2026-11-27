#include "Geocoder.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace geo {

QString Place::label() const
{
    QStringList parts { name };
    if (!admin1.isEmpty() && admin1 != name) parts << admin1;
    if (!country.isEmpty()) parts << country;
    return parts.join(", ");
}

Geocoder::Geocoder(QObject* parent) : QObject(parent) {}

void Geocoder::search(const QString& rawQuery)
{
    if (m_pending) {
        m_pending->disconnect(this);
        m_pending->abort();
        m_pending->deleteLater();
    }

    const QString query = rawQuery.trimmed();
    // Open-Meteo matches the place name only; anything after the first comma filters results.
    const QString name = query.section(',', 0, 0).trimmed();
    const QStringList filters = query.section(',', 1).split(',', Qt::SkipEmptyParts);

    if (name.size() < 2) {
        emit finished(rawQuery, {});
        return;
    }

    QUrl url("https://geocoding-api.open-meteo.com/v1/search");
    QUrlQuery q;
    q.addQueryItem("name", name);
    q.addQueryItem("count", filters.isEmpty() ? "10" : "50");
    q.addQueryItem("language", "en");
    q.addQueryItem("format", "json");
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "DracoVed/0.1");
    req.setTransferTimeout(10000);

    QNetworkReply* reply = m_nam.get(req);
    m_pending = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, rawQuery, filters] {
        reply->deleteLater();
        if (m_pending == reply) m_pending = nullptr;

        if (reply->error() != QNetworkReply::NoError) {
            emit failed(rawQuery, reply->errorString());
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        if (root.contains("error")) {
            emit failed(rawQuery, root.value("reason").toString("Geocoding error"));
            return;
        }

        QList<Place> places;
        for (const QJsonValue& v : root.value("results").toArray()) {
            const QJsonObject o = v.toObject();
            Place p;
            p.name = o.value("name").toString();
            p.admin1 = o.value("admin1").toString();
            p.country = o.value("country").toString();
            p.timezone = o.value("timezone").toString();
            p.latitude = o.value("latitude").toDouble();
            p.longitude = o.value("longitude").toDouble();
            p.population = o.value("population").toInteger();
            if (p.timezone.isEmpty()) continue;

            bool keep = true;
            for (const QString& f : filters) {
                const QString t = f.trimmed();
                if (t.isEmpty()) continue;
                if (!p.admin1.contains(t, Qt::CaseInsensitive) && !p.country.contains(t, Qt::CaseInsensitive)
                    && o.value("country_code").toString().compare(t, Qt::CaseInsensitive) != 0
                    && !o.value("admin2").toString().contains(t, Qt::CaseInsensitive)) {
                    keep = false;
                    break;
                }
            }
            if (keep) places << p;
        }
        if (places.size() > 10) places = places.mid(0, 10);
        emit finished(rawQuery, places);
    });
}

} // namespace geo
