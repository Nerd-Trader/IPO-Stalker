#include <QDebug>
#include <QPointer>

#include "data-source.hpp"

#define DATA_SOURCE_REQUEST_TIMEOUT 30 // Seconds

DataSource::DataSource(QObject* parent) : QObject(parent)
{
    health.name = name;
    timer = new QTimer(this);

    // Periodic runs
    connect(timer, &QTimer::timeout, this, &DataSource::queryDataSlot);
    connect(this, &DataSource::ipoInfoObtainedSignal, this, [this](const QList<Ipo>& ipos) {
        health.lastRecordCount += static_cast<int>(ipos.size());
        health.lastSuccess = QDateTime::currentDateTime();
        health.lastError.clear();
        emit statusChangedSignal();
    });
}

DataSource::~DataSource()
{
}

void DataSource::get(const QUrl& url, const ReplyHandler& handler, const Headers& headers)
{
    if (networkAccessManager == nullptr) {
        networkAccessManager = new QNetworkAccessManager(this);
    }

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, DATA_SOURCE_USER_AGENT);
    request.setRawHeader("Accept-Language", "en-US,en;q=0.7");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    request.setTransferTimeout(DATA_SOURCE_REQUEST_TIMEOUT * 1000);
#endif
    for (const QPair<QByteArray, QByteArray>& header : headers) {
        request.setRawHeader(header.first, header.second);
    }

    activeRequests++;
    health.inProgress = true;
    emit statusChangedSignal();

    QNetworkReply* reply = networkAccessManager->get(request);
    QPointer<DataSource> self(this);

    connect(reply, &QNetworkReply::finished, this, [self, reply, handler]() {
        reply->deleteLater();

        if (self.isNull()) {
            return;
        }

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();

        self->activeRequests = qMax(0, self->activeRequests - 1);
        self->health.lastHttpStatus = status;

        if (reply->error() != QNetworkReply::NoError) {
            self->health.lastError = status > 0
                ? QString("HTTP %1: %2").arg(status).arg(reply->errorString())
                : reply->errorString();
#ifdef DEBUG
            qDebug().noquote() << QString("[%1] %2: %3").arg(*self->getName(), reply->url().toString(), reply->errorString());
#endif
        } else if (status != 200) {
            self->health.lastError = QString("HTTP %1").arg(status);
        } else {
            self->health.lastError.clear();
            self->health.lastSuccess = QDateTime::currentDateTime();
        }

        handler(status, body);

        self->health.inProgress = self->activeRequests > 0;
        emit self->statusChangedSignal();
    });
}

const QString* DataSource::getName()
{
    return &name;
}

const DataSource::HealthStatus& DataSource::healthStatus() const
{
    return health;
}

bool DataSource::isEnabled() const
{
    return health.enabled;
}

void DataSource::setEnabled(bool enabled)
{
    if (health.enabled == enabled) {
        return;
    }

    health.enabled = enabled;
    if (!enabled) {
        health.inProgress = false;
    }
    emit statusChangedSignal();
}

void DataSource::reportNotice(const QString& message)
{
    health.lastError = message;
    health.inProgress = activeRequests > 0;
    emit statusChangedSignal();
}

void DataSource::queryDataSlot()
{
    if (!health.enabled) {
        return;
    }

    health.lastAttempt = QDateTime::currentDateTime();
    health.lastRecordCount = 0;
    health.lastError.clear();
    emit statusChangedSignal();

    queryData();
}

void DataSource::refreshNow()
{
    queryDataSlot();
}

void DataSource::setName(const QString name)
{
    // Make sure the name only gets set once
    if (this->name == DATA_SOURCE_DEFAULT_NAME) {
        this->name = name;
        this->health.name = name;
    }
}

void DataSource::setNetworkAccessManager(QNetworkAccessManager* manager)
{
    networkAccessManager = manager;
}

void DataSource::setQueryInterval(const int seconds)
{
    queryInterval = seconds;
}

void DataSource::start()
{
    // Initial run
    if (health.enabled) {
        queryDataSlot();
    }

    // Consequent periodic runs
    if (queryInterval > 0) {
        timer->start(queryInterval * 1000);
    }
}
