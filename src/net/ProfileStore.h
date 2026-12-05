#pragma once

#include <QString>

namespace nonetgrid {

/// Local, account-free identity for the online mode: the server address, the
/// display name and the device token handed out on the first connection.
class ProfileStore
{
public:
    ProfileStore();

    /// Built-in server address; there is no user-facing server field.
    QString serverUrl() const;

    /// Leaderboard / HTTP endpoint. Defaults to the production HTTPS path and
    /// switches to host:11470 for local / tailnet addresses.
    QString apiBase() const;
    void setApiBase(const QString &baseUrl);

    QString nickname() const;
    void setNickname(const QString &name);
    /// Returns the stored nickname, creating and persisting a friendly default
    /// ("玩家3F2A") on first use.
    QString ensureNickname();

    QString token() const;
    void setToken(const QString &token);

    static QString defaultServerUrl();
    static QString defaultApiBase();
    static QString suggestNickname();

private:
    static QString key(const char *name);
};

}  // namespace nonetgrid
