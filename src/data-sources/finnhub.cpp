/*
 * IPO Stalker data source: US IPOs
 * API Spec: https://finnhub.io/docs/api
 *
 */

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QUrlQuery>

#include "data-sources/finnhub.hpp"
#include "db.hpp"
#include "ipo.hpp"

#ifdef DEBUG
#include <QDebug>
#endif

#define DATA_SOURCE_FINNHUB_DATE_FORMAT "yyyy-MM-dd"
#define DATA_SOURCE_FINNHUB_SOURCE_NAME "finnhub.io"

DataSourceFinnhub::DataSourceFinnhub(QObject *parent) : DataSource(parent)
{
    DataSource::setName(DATA_SOURCE_FINNHUB_SOURCE_NAME);
    DataSource::setQueryInterval(1 * 60 * 60);

    settings = new Settings();
}

DataSourceFinnhub::~DataSourceFinnhub()
{
    delete settings;
}

QString DataSourceFinnhub::getCurrentDate(int monthDiff)
{
    QDate now = QDate::currentDate();
    now = now.addMonths(monthDiff);
    return now.toString(DATA_SOURCE_FINNHUB_DATE_FORMAT);
}

void DataSourceFinnhub::queryData()
{
    settings->sync();
    const QString finnhubApiKey = settings->get("Secrets/finnhubApiKey").trimmed();
    if (finnhubApiKey.isEmpty()) {
        reportNotice(tr("API key not configured"));
#ifdef DEBUG
        qDebug().noquote() << "No API key found for" << *getName();
#endif
        return;
    }

    QUrlQuery query;
    QUrl url = QUrl("https://finnhub.io/api/v1/calendar/ipo");

    query.addQueryItem("from", getCurrentDate(-1));
    query.addQueryItem("to", getCurrentDate(3));
    url.setQuery(query);

    get(url, [this](int status, const QByteArray& body) {
        parseReply(status, body);
    }, { { "X-Finnhub-Token", finnhubApiKey.toUtf8() } });
}

QList<Ipo> DataSourceFinnhub::parseCalendar(const QByteArray& json)
{
    QList<Ipo> ipos;
    QJsonParseError jsonParseError;
    const QJsonDocument jsonDocument = QJsonDocument::fromJson(json, &jsonParseError);
    if (jsonParseError.error != QJsonParseError::NoError || !jsonDocument.isObject()) {
        return ipos;
    }

    const QJsonObject jsonRoot = jsonDocument.object();
    if (!jsonRoot.contains("ipoCalendar") || !jsonRoot["ipoCalendar"].isArray()) {
        return ipos;
    }

    const QJsonArray dataArray = jsonRoot["ipoCalendar"].toArray();
    for (const QJsonValue& item : dataArray) {
        if (!item.isObject()) {
            continue;
        }
        const QJsonObject ipoObj = item.toObject();
        const QString name = ipoObj["name"].toString().trimmed();
        if (name.isEmpty()) {
            continue;
        }

        Ipo ipo;
        ipo.company_name = name;

        const QString statusString = ipoObj["status"].toString().trimmed().toLower();
        if (statusString == "filed") {
            ipo.status = IPO_STATUS_FILED;
        } else if (statusString == "expected") {
            ipo.status = IPO_STATUS_EXPECTED;
        } else if (statusString == "priced") {
            ipo.status = IPO_STATUS_PRICED;
        } else if (statusString == "withdrawn") {
            ipo.status = IPO_STATUS_WITHDRAWN;
        } else {
            ipo.status = IPO_STATUS_UNKNOWN;
        }

        const QDate parsedDate = QDate::fromString(ipoObj["date"].toString().trimmed(), DATA_SOURCE_FINNHUB_DATE_FORMAT);
        const QDateTime date = parsedDate.isValid() ? QDateTime(parsedDate, QTime(0, 0)) : QDateTime();
        if (ipo.status == IPO_STATUS_FILED) {
            ipo.filed_date = date;
        } else if (ipo.status == IPO_STATUS_EXPECTED) {
            ipo.expected_date = date;
        } else if (ipo.status == IPO_STATUS_PRICED) {
            ipo.priced_date = date;
        } else if (ipo.status == IPO_STATUS_WITHDRAWN) {
            ipo.withdrawn_date = date;
        }

        ipo.region = IPO_REGION_NA_USA;
        ipo.stock_exchange = ipoObj["exchange"].toString().trimmed();
        if (ipo.stock_exchange == "N/A") {
            ipo.stock_exchange.clear();
        }
        ipo.ticker = Db::sanitizeTicker(ipoObj["symbol"].toString());

        ipos.append(ipo);
    }

    return ipos;
}

void DataSourceFinnhub::parseReply(int status, const QByteArray& body)
{
    if (status != 200) {
        return;
    }

    const QList<Ipo> ipos = parseCalendar(body);
    if (!ipos.isEmpty()) {
        emit ipoInfoObtainedSignal(ipos);
    }
}
