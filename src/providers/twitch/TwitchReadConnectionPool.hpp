#pragma once

#include <IrcMessage>
#include <pajlada/signals/signal.hpp>
#include <QObject>
#include <QSet>
#include <QString>

namespace chatterino {

class TwitchChannel;
class TwitchIrcServer;

class TwitchReadConnectionPool : public QObject
{
public:
    TwitchReadConnectionPool(TwitchIrcServer *parent);

    virtual void onChannelCreated(TwitchChannel &channel) = 0;
    virtual void reconnect() = 0;
    virtual void close() = 0;

    // profiles: the following hooks are used when the active profile changes.
    // The default implementations do nothing (anonymous pools never expose
    // the account in a chat).

    /// PART every channel whose name is not in @a keep and don't join it
    /// again until it's requested again (see unsuppress) or destroyed.
    /// If @a pauseJoins is set, no JOIN is sent at all until the connection
    /// is re-established (see resumeJoins).
    virtual void prepareProfileSwitch(const QSet<QString> &keep,
                                      bool pauseJoins)
    {
        (void)keep;
        (void)pauseJoins;
    }

    /// A channel that was suppressed by prepareProfileSwitch was requested
    /// again - join it (if possible).
    virtual void unsuppress(const QString &name)
    {
        (void)name;
    }

    /// Allow JOINs again (the connection was re-established for the new
    /// account).
    virtual void resumeJoins()
    {
    }

    pajlada::Signals::Signal<Communi::IrcMessage *> messageReceived;
    pajlada::Signals::Signal<Communi::IrcPrivateMessage *>
        privateMessageReceived;
};

class TwitchReadConnectionPoolSingle;
class TwitchReadConnectionPoolMulti;

TwitchReadConnectionPool *createTwitchConnectionPool(TwitchIrcServer *parent,
                                                     bool multi);

}  // namespace chatterino
