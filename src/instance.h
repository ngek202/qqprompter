#pragma once

#include <QLocalServer>
#include <QLockFile>
#include <functional>

class Instance {
public:
    enum class Result { Primary, Forwarded, Failed };

    explicit Instance(const QString &socketPath);
    Result start(bool toggle);
    void handle(std::function<void(bool toggle)> command);
    void stop();

private:
    QString m_socketPath;
    QLockFile m_lock;
    QLocalServer m_server;
};
