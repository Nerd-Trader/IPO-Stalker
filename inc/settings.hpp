#pragma once

#include <QSettings>

class Settings
{
public:
    explicit Settings();
    ~Settings();

    QString get(QString key);
    bool getBool(const QString& key, bool defaultValue) const;
    int getInt(const QString& key, int defaultValue) const;
    void set(QString key, QString value);
    void sync();

    QString filePath();

private:
    QSettings *settings;
};
