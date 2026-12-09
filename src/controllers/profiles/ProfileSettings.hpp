// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringView>

/// Profiles: the settings every profile has for itself.
///
/// Everything else (appearance, behavior, ...) is shared by all profiles.
/// Per profile are:
///  - highlights, ignores, filters, nicknames, moderation buttons, external
///    tools, muted channels, logged channels and live notifications
///    (settings.json, see isProfileSettingPath),
///  - custom commands (commands.json),
///  - custom user colors (user-data.json - notes are shared).
///
/// A profile that doesn't have saved settings yet gets the defaults.
namespace chatterino::profiles {

/// Returns true if the setting at `path` belongs to a profile
bool isProfileSettingPath(QStringView path);

/// The data of the active profile, as stored in its folder
struct ProfileData {
    /// setting path -> value (only settings that differ from the default)
    QJsonObject settings;
    /// custom commands
    QJsonArray commands;
    /// user ID -> color name (#rrggbb / #aarrggbb)
    QJsonObject userColors;
};

/// Collects the profile data from the running application
ProfileData captureProfileData();

/// Applies `data` to the running application. Settings missing from `data`
/// are reset to their default value.
void applyProfileData(const ProfileData &data);

/// Reads the data stored in `directory` (missing files are empty)
ProfileData readProfileData(const QString &directory);

/// Writes `data` into `directory`. Returns false if a file couldn't be
/// written.
bool writeProfileData(const QString &directory, const ProfileData &data);

/// Returns true if `directory` contains any profile data
bool hasProfileData(const QString &directory);

}  // namespace chatterino::profiles
