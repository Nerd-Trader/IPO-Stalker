#include "settings.hpp"

Settings::Settings()
{
    settings = new QSettings(QSettings::IniFormat,
                             QSettings::UserScope,
                             PROG_NAME, PROG_NAME,
                             nullptr);
}

Settings::~Settings()
{
    delete settings;
}

QString Settings::get(QString key)
{
    if (settings->contains(key)) {
        return settings->value(key).toString();
    } else {
        return QString();
    }
}

bool Settings::getBool(const QString& key, bool defaultValue) const
{
    if (!settings->contains(key)) {
        return defaultValue;
    }

    return settings->value(key, defaultValue).toBool();
}

int Settings::getInt(const QString& key, int defaultValue) const
{
    if (!settings->contains(key)) {
        return defaultValue;
    }

    bool ok = false;
    const int val = settings->value(key).toInt(&ok);
    return ok ? val : defaultValue;
}

void Settings::set(QString key, QString value)
{
    settings->setValue(key, value);
    settings->sync();
}

void Settings::sync()
{
    settings->sync();
}

QString Settings::filePath()
{
    return settings->fileName();
}
