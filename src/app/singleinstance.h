#pragma once

#include <QLocalServer>
#include <QObject>

namespace ec {

/// Allows one running copy per user. Two copies would fight over the shortcuts.
class SingleInstance : public QObject {
    Q_OBJECT
public:
    explicit SingleInstance(QString name, QObject *parent = nullptr);

    /// True if this is the first copy. Otherwise the first one is asked to show
    /// itself, and this process should exit.
    [[nodiscard]] bool acquire();

Q_SIGNALS:
    void activationRequested();

private:
    QString m_name;
    QLocalServer m_server;
};

} // namespace ec
