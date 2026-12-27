#pragma once

#include "data-source.hpp"
#include "settings.hpp"

class DataSourceFinnhub : public DataSource
{
public:
    explicit DataSourceFinnhub(QObject *parent = nullptr);
    ~DataSourceFinnhub();

    void queryData() final;

    static QList<Ipo> parseCalendar(const QByteArray& json);

private:
    QString getCurrentDate(int monthDiff);
    void parseReply(int status, const QByteArray& body);

    Settings *settings;
};
