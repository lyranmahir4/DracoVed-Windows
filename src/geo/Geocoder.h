#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkReply;

namespace geo {

struct Place {
    QString name;
    QString admin1;     // state / province
    QString country;
    QString timezone;   // IANA id, e.g. "Asia/Dhaka"
    double latitude = 0;
    double longitude = 0;
    qint64 population = 0;

    QString label() const;   // "Springfield, Missouri, United States"
};

// Place-name search using the free Open-Meteo geocoding API (no key, no account;
// free for non-commercial use). Only the typed place name is sent.
class Geocoder : public QObject {
    Q_OBJECT
public:
    explicit Geocoder(QObject* parent = nullptr);

    // Starts a search, cancelling any search still running.
    // "Paris, Texas" searches "Paris" and keeps results whose region/country match "Texas".
    void search(const QString& query);

signals:
    void finished(const QString& query, const QList<geo::Place>& places);
    void failed(const QString& query, const QString& error);

private:
    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_pending;
};

} // namespace geo
