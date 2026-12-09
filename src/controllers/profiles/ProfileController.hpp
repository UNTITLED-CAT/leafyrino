// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <pajlada/signals/signalholder.hpp>
#include <QString>

#include <memory>
#include <optional>

namespace chatterino {

class Args;
class Paths;
class TwitchAccount;

/// Profiles: every Twitch account has its own set of windows, tabs and
/// splits, and its own highlights, ignores, filters, commands, ... (see
/// ProfileSettings.hpp).
///
/// The layout of the *active* profile lives in the regular
/// `Settings/window-layout.json`. Inactive profiles are stored in
/// `Settings/profiles/<user-id>/` (window-layout.json, settings.json,
/// commands.json, user-colors.json). The active profile and an
/// unfinished switch are recorded in `Settings/profiles/state.json`.
///
/// Switching from account A to account B (see switchProfile):
///  1. the layout of A is written to A's folder,
///  2. the layout of B is loaded,
///  3. every joined channel that B doesn't use is parted and JOINs are
///     paused until the connection for B is up,
///  4. all windows and tabs are replaced with the layout of B,
///  5. only then the account actually changes (and reconnects).
///
/// Logging out (anonymous) keeps the active profile and its tabs.
class ProfileController
{
public:
    explicit ProfileController(const Paths &paths);
    ~ProfileController();

    ProfileController(const ProfileController &) = delete;
    ProfileController(ProfileController &&) = delete;
    ProfileController &operator=(const ProfileController &) = delete;
    ProfileController &operator=(ProfileController &&) = delete;

    /// Must be called after the accounts were loaded and the window manager
    /// was initialized.
    void initialize(const Args &args);

    /// Profiles are disabled for embeds and when settings aren't saved.
    bool isEnabled() const;

    /// User-ID of the active profile, empty if no account has been used yet.
    const QString &activeProfileID() const;

    /// Directory of a profile: `Settings/profiles/<user-id>`.
    QString profileDirectory(const QString &userID) const;

    /// Writes the current windows into the folder of the active profile.
    void saveActiveProfile();

private:
    struct PendingSwitch {
        QString from;
        QString to;
        QString stage;
    };

    void onAccountWillChange(const std::shared_ptr<TwitchAccount> &oldAccount,
                             const std::shared_ptr<TwitchAccount> &newAccount);

    /// Replaces the layout of @a fromID (may be empty: the current layout
    /// belongs to nobody) with the layout of @a toID.
    void switchProfile(const QString &fromID, const QString &toID,
                       const QString &toLogin);

    /// The current layout becomes the layout of @a userID.
    void adoptCurrentLayout(const QString &userID, const QString &login);

    QString layoutPath(const QString &userID) const;
    bool writeCurrentLayout(const QString &userID);
    void writeProfileMeta(const QString &userID, const QString &login);

    bool readState();
    void writeState();

    /// Copies the settings files into `profiles/<prefix><date>/`
    void backupBeforeFirstMigration(const QString &prefix);

    const QString settingsDirectory_;
    const QString profilesDirectory_;
    const QString statePath_;

    QString active_;
    std::optional<PendingSwitch> pending_;

    bool enabled_ = false;
    bool switching_ = false;

    pajlada::Signals::SignalHolder signalHolder_;
};

}  // namespace chatterino
