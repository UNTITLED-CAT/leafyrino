// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringView>

#include <cstdint>
#include <optional>
#include <vector>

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

/// The parts of a profile that can be copied, exported and imported on their
/// own
enum class Category : std::uint8_t {
    Tabs,
    Highlights,
    Ignores,
    Filters,
    Nicknames,
    Moderation,
    ExternalTools,
    MutedChannels,
    LoggedChannels,
    LiveNotifications,
    Commands,
    UserColors,
};

struct CategoryInfo {
    Category category;
    /// Stable key used in exported files
    QString key;
    /// Name shown in the UI
    QString name;
};

/// All categories, in the order they're shown
const std::vector<CategoryInfo> &categories();

/// The category of a profile setting, if `path` is one
std::optional<Category> categoryForSettingPath(QStringView path);


/// The data of the active profile, as stored in its folder
struct ProfileData {
    /// setting path -> value (only settings that differ from the default)
    QJsonObject settings;
    /// custom commands
    QJsonArray commands;
    /// user ID -> color name (#rrggbb / #aarrggbb)
    QJsonObject userColors;
};

/// Returns a copy of `target` where the selected categories are taken from
/// `source` (Category::Tabs is ignored, layouts aren't part of ProfileData)
ProfileData mergeProfileData(const ProfileData &target,
                             const ProfileData &source,
                             const QSet<Category> &selected);

/// Collects the profile data from the running application
ProfileData captureProfileData();

/// Applies `data` to the running application. Settings missing from `data`
/// are reset to their default value.
void applyProfileData(const ProfileData &data);

/// Applies only the selected categories of `data`
void applyProfileData(const ProfileData &data, const QSet<Category> &selected);

/// Reads the data stored in `directory` (missing files are empty)
ProfileData readProfileData(const QString &directory);

/// Writes `data` into `directory`. Returns false if a file couldn't be
/// written.
bool writeProfileData(const QString &directory, const ProfileData &data);

/// Returns true if `directory` contains any profile data
bool hasProfileData(const QString &directory);

}  // namespace chatterino::profiles
