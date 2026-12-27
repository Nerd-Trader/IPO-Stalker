#include <QCryptographicHash>
#include <QDir>
#include <QLocalSocket>
#include <QStandardPaths>

#include "runguard.hpp"

namespace
{

QString keyHash(const QString& key)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex()
    );
}

QString lockFilePath(const QString& key)
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty()) {
        dir = QDir::tempPath();
    }

    return dir + QDir::separator() + keyHash(key) + ".lock";
}

QString localServerName(const QString& key)
{
    // Keep short so Unix domain socket paths stay well below macOS's 104-byte sun_path limit
    return QString(PROG_NAME "-") + keyHash(key).left(16);
}

}

RunGuard::RunGuard(const QString& key, QObject* parent) :
    QObject(parent),
    serverName(localServerName(key)),
    lockFile(lockFilePath(key))
{
    // Never consider a lock held by a live process stale
    lockFile.setStaleLockTime(0);
}

RunGuard::~RunGuard()
{
    release();
}

bool RunGuard::tryToRun()
{
    return lockFile.tryLock(0);
}

bool RunGuard::notifyRunningInstance()
{
    QLocalSocket socket;
    socket.connectToServer(serverName);
    if (!socket.waitForConnected(500)) {
        return false;
    }

    socket.write("show\n");
    socket.flush();
    socket.waitForBytesWritten(500);
    socket.disconnectFromServer();

    return true;
}

void RunGuard::startListening()
{
    if (!lockFile.isLocked() || server != nullptr) {
        return;
    }

    // Safe to remove any leftover socket from a crashed run because we hold the lock file
    QLocalServer::removeServer(serverName);

    server = new QLocalServer(this);
    server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!server->listen(serverName)) {
        delete server;
        server = nullptr;
        return;
    }

    connect(server, &QLocalServer::newConnection, this, [this]() {
        while (QLocalSocket* client = server->nextPendingConnection()) {
            if (client->state() == QLocalSocket::UnconnectedState) {
                client->deleteLater();
            } else {
                connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
                client->disconnectFromServer();
            }
            emit activationRequested();
        }
    });
}

void RunGuard::release()
{
    if (server != nullptr) {
        server->close();
        delete server;
        server = nullptr;
    }

    if (lockFile.isLocked()) {
        lockFile.unlock();
    }
}
