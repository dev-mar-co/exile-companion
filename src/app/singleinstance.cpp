#include "app/singleinstance.h"

#include <QLocalSocket>
#include <QLoggingCategory>

namespace ec {

SingleInstance::SingleInstance(QString name, QObject *parent)
    : QObject(parent), m_name(std::move(name))
{
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server.nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            Q_EMIT activationRequested();
        }
    });
}

bool SingleInstance::acquire()
{
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (socket.waitForConnected(300)) {
        socket.disconnectFromServer();
        return false;
    }
    // Left behind by a crash: nobody answered on it.
    QLocalServer::removeServer(m_name);
    if (!m_server.listen(m_name))
        qWarning() << "Could not guard against a second copy:" << m_server.errorString();
    return true;
}

} // namespace ec
