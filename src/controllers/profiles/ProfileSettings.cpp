// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/profiles/ProfileSettings.hpp"

#include "Application.hpp"
#include "common/QLogging.hpp"
#include "controllers/commands/Command.hpp"
#include "controllers/commands/CommandController.hpp"
#include "controllers/userdata/UserDataController.hpp"
#include "debug/AssertInGuiThread.hpp"
#include "singletons/Settings.hpp"
#include "util/CombinePath.hpp"
#include "util/RapidjsonHelpers.hpp"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <rapidjson/document.h>

#include <algorithm>
#include <array>
#include <optional>
#include <unordered_map>
#include <vector>

namespace {

using namespace chatterino;

const QString SETTINGS_FILENAME = QStringLiteral("settings.json");
const QString COMMANDS_FILENAME = QStringLiteral("commands.json");
const QString USER_COLORS_FILENAME = QStringLiteral("user-colors.json");

/// Settings (and everything below them) that belong to a profile
const std::array<QStringView, 9> PROFILE_SETTING_PREFIXES{
    u"/highlighting",
    u"/ignore",
    u"/filtering",
    u"/nicknames",
    u"/moderation",
    u"/external",
    u"/pings/muted",
    u"/logging/channels",
    u"/notifications/twitch",
};

/// Returns true if `path` is `prefix` or inside of it
bool isUnder(QStringView path, QStringView prefix)
{
    return path.startsWith(prefix) &&
           (path.size() == prefix.size() || path.at(prefix.size()) == u'/');
}

std::optional<QJsonDocument> readJson(const QString &path)
{
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
    {
        return std::nullopt;
    }

    QJsonParseError err;
    auto document = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError)
    {
        qCWarning(chatterinoProfiles)
            << "Failed to parse" << path << err.errorString();
        return std::nullopt;
    }
    return document;
}

bool writeJson(const QString &path, const QJsonDocument &document)
{
    QDir().mkpath(QFileInfo(path).absolutePath());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        qCWarning(chatterinoProfiles)
            << "Failed to open" << path << file.errorString();
        return false;
    }

    file.write(document.toJson(QJsonDocument::Indented));
    if (!file.commit())
    {
        qCWarning(chatterinoProfiles)
            << "Failed to write" << path << file.errorString();
        return false;
    }
    return true;
}

QJsonArray captureCommands()
{
    QJsonArray commands;

    auto *controller = getApp()->getCommands();
    if (controller == nullptr)
    {
        return commands;
    }

    for (const auto &command : controller->items.raw())
    {
        rapidjson::Document document;
        auto value = pajlada::Serialize<Command>::get(command,
                                                      document.GetAllocator());
        auto parsed =
            QJsonDocument::fromJson(rj::stringify(value).toUtf8()).object();
        if (!parsed.isEmpty())
        {
            commands.append(parsed);
        }
    }
    return commands;
}

void applyCommands(const QJsonArray &commands)
{
    auto *controller = getApp()->getCommands();
    if (controller == nullptr)
    {
        return;
    }

    std::vector<Command> parsed;
    for (const auto &value : commands)
    {
        if (!value.isObject())
        {
            continue;
        }

        const auto json =
            QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact);
        rapidjson::Document document;
        document.Parse(json.constData(), static_cast<size_t>(json.size()));
        if (document.HasParseError())
        {
            continue;
        }

        bool error = false;
        auto command = pajlada::Deserialize<Command>::get(document, &error);
        if (command.name.isEmpty())
        {
            continue;
        }
        parsed.push_back(std::move(command));
    }

    controller->items.clear();
    for (const auto &command : parsed)
    {
        controller->items.append(command);
    }
}

UserDataController *userDataController()
{
    return dynamic_cast<UserDataController *>(getApp()->getUserData());
}

QJsonObject captureUserColors()
{
    QJsonObject colors;

    auto *controller = userDataController();
    if (controller == nullptr)
    {
        return colors;
    }

    for (const auto &[userID, color] : controller->userColors())
    {
        colors.insert(userID, color.name(QColor::HexArgb));
    }
    return colors;
}

void applyUserColors(const QJsonObject &colors)
{
    auto *controller = userDataController();
    if (controller == nullptr)
    {
        return;
    }

    std::unordered_map<QString, QColor> parsed;
    for (auto it = colors.begin(); it != colors.end(); ++it)
    {
        QColor color(it.value().toString());
        if (color.isValid())
        {
            parsed.emplace(it.key(), color);
        }
    }

    controller->replaceUserColors(parsed);
}

}  // namespace

namespace chatterino::profiles {

bool isProfileSettingPath(QStringView path)
{
    return std::ranges::any_of(PROFILE_SETTING_PREFIXES,
                               [&](QStringView prefix) {
                                   return isUnder(path, prefix);
                               });
}

ProfileData captureProfileData()
{
    assertInGuiThread();

    ProfileData data;

    const auto values = getSettings()->registeredValues();
    for (auto it = values.begin(); it != values.end(); ++it)
    {
        if (isProfileSettingPath(it.key()))
        {
            data.settings.insert(it.key(), it.value());
        }
    }

    data.commands = captureCommands();
    data.userColors = captureUserColors();

    return data;
}

void applyProfileData(const ProfileData &data)
{
    assertInGuiThread();

    getSettings()->applyValues(data.settings, [](const QString &path) {
        return isProfileSettingPath(path);
    });
    applyCommands(data.commands);
    applyUserColors(data.userColors);

    qCInfo(chatterinoProfiles)
        << "Applied profile data:" << data.settings.size() << "settings,"
        << data.commands.size() << "commands," << data.userColors.size()
        << "user colors";
}

ProfileData readProfileData(const QString &directory)
{
    ProfileData data;

    if (auto settings = readJson(combinePath(directory, SETTINGS_FILENAME));
        settings && settings->isObject())
    {
        // never apply something that doesn't belong to a profile
        const auto object = settings->object();
        for (auto it = object.begin(); it != object.end(); ++it)
        {
            if (isProfileSettingPath(it.key()))
            {
                data.settings.insert(it.key(), it.value());
            }
        }
    }

    if (auto commands = readJson(combinePath(directory, COMMANDS_FILENAME));
        commands && commands->isArray())
    {
        data.commands = commands->array();
    }

    if (auto colors = readJson(combinePath(directory, USER_COLORS_FILENAME));
        colors && colors->isObject())
    {
        data.userColors = colors->object();
    }

    return data;
}

bool writeProfileData(const QString &directory, const ProfileData &data)
{
    bool ok = true;
    ok &= writeJson(combinePath(directory, SETTINGS_FILENAME),
                    QJsonDocument(data.settings));
    ok &= writeJson(combinePath(directory, COMMANDS_FILENAME),
                    QJsonDocument(data.commands));
    ok &= writeJson(combinePath(directory, USER_COLORS_FILENAME),
                    QJsonDocument(data.userColors));
    return ok;
}

bool hasProfileData(const QString &directory)
{
    return QFile::exists(combinePath(directory, SETTINGS_FILENAME));
}

}  // namespace chatterino::profiles
