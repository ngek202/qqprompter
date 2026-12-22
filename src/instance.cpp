#include "instance.h"

#include <QElapsedTimer>
#include <QLocalSocket>
#include <QThread>
#include <QTimer>
#include <utility>

Instance::Instance(const QString &socketPath)
    : m_socketPath(socketPath), m_lock(socketPath + ".lock") {
    m_lock.setStaleLockTime(0);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
}

Instance::Result Instance::start(bool toggle) {
    QElapsedTimer elapsed;
    elapsed.start();
    do {
        if (m_lock.tryLock()) {
            QLocalServer::removeServer(m_socketPath);
            return m_server.listen(m_socketPath) ? Result::Primary : Result::Failed;
        }
        if (m_lock.error() != QLockFile::LockFailedError)
            return Result::Failed;

        QLocalSocket socket;
        socket.connectToServer(m_socketPath);
        if (socket.state() == QLocalSocket::ConnectedState || socket.waitForConnected(100)) {
            const auto readReply = [&socket] {
                if (socket.bytesAvailable() || socket.waitForReadyRead(2500))
                    return socket.read(1);
                return QByteArray();
            };
            if (readReply() == "H") {
                if (socket.write(toggle ? "T" : "S", 1) == 1)
                    socket.flush();
                const auto reply = readReply();
                if (reply == "K")
                    return Result::Forwarded;
                // Replay only when the closing reader explicitly declined the command.
                if (reply != "R")
                    return Result::Failed;
            }
        }
        QThread::msleep(25);
    } while (elapsed.elapsed() < 2500);
    return Result::Failed;
}

void Instance::handle(std::function<void(bool)> command) {
    const auto accept = [this, command = std::move(command)] {
        while (auto *socket = m_server.nextPendingConnection()) {
            socket->setReadBufferSize(1);
            const auto readCommand = [socket, command] {
                const auto request = socket->read(1);
                if (request.isEmpty())
                    return;
                if (request == "T" || request == "S") {
                    command(request == "T");
                    socket->write("K", 1);
                }
                socket->disconnectFromServer();
            };
            QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QLocalSocket::readyRead, socket, readCommand);
            QTimer::singleShot(3000, socket, &QLocalSocket::abort);
            socket->write("H", 1);
            readCommand();
        }
    };
    QObject::connect(&m_server, &QLocalServer::newConnection, &m_server, accept);
    accept();
}

void Instance::stop() {
    m_server.close();
    for (auto *socket : m_server.findChildren<QLocalSocket *>(Qt::FindDirectChildrenOnly)) {
        if (socket->state() == QLocalSocket::ConnectedState) {
            // A connected socket is still awaiting its command; handled ones are closing.
            socket->write("R", 1);
            socket->flush();
            socket->disconnectFromServer();
        }
    }
}
