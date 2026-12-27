#pragma once

#include <QLocalServer>
#include <QLockFile>
#include <QObject>
#include <QString>

// Ensures only one instance of the program runs per user, and lets a second launch
// raise the already-running window (e.g. when minimized to the system tray).
// Uses a lock file, which (unlike shared memory) can't be left dangling after a crash.
class RunGuard : public QObject
{
    Q_OBJECT

public:
    explicit RunGuard(const QString& key, QObject* parent = nullptr);
    ~RunGuard();

    bool tryToRun();
    bool notifyRunningInstance();
    void startListening();
    void release();

signals:
    void activationRequested();

private:
    QString serverName;
    QLockFile lockFile;
    QLocalServer* server = nullptr;

    Q_DISABLE_COPY(RunGuard)
};
