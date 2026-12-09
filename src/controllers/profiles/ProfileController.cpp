// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/profiles/ProfileController.hpp"

#include "Application.hpp"
#include "common/Args.hpp"
#include "common/QLogging.hpp"
#include "common/WindowDescriptors.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "controllers/profiles/ProfileLayout.hpp"
#include "debug/AssertInGuiThread.hpp"
#include "providers/twitch/TwitchAccount.hpp"
#include "providers/twitch/TwitchIrcServer.hpp"
#include "singletons/Paths.hpp"
#include "singletons/WindowManager.hpp"
#include "util/CombinePath.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QScopeGuard>

#include <algorithm>

namespace {

using namespace chatterino;

constexpr int STATE_VERSION = 1;
constexpr int PROFILE_VERSION = 1;

const QString STATE_FILENAME = QStringLiteral("state.json");
const QString PROFILE_FILENAME = QStringLiteral("profile.json");
const QString LAYOUT_FILENAME = QStringLiteral("window-layout.json");

/// Twitch user IDs are numeric. Anything else must never become part of a
/// path.
bool isSafeID(const QString &id)
{
    if (id.isEmpty() || id.size() > 64)
    {
        return false;
    }
    return std::ranges::all_of(id, [](QChar c) {
        return c.isLetterOrNumber() || c == u'_' || c == u'-';
    });
}

QString nowString()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

bool writeJsonFile(const QString &path, const QJsonDocument &document)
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

std::optional<QJsonObject> readJsonObject(const QString &path)
{
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
    {
        return std::nullopt;
    }

    QJsonParseError err;
    auto document = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !document.isObject())
    {
        qCWarning(chatterinoProfiles)
            << "Failed to parse" << path << err.errorString();
        return std::nullopt;
    }
    return document.object();
}

QString accountID(const std::shared_ptr<TwitchAccount> &account)
{
    if (!account || account->isAnon())
    {
        return {};
    }
    return account->getUserId();
}

QString accountLogin(const std::shared_ptr<TwitchAccount> &account)
{
    if (!account || account->isAnon())
    {
        return {};
    }
    return account->getUserName();
}

}  // namespace

namespace chatterino {

ProfileController::ProfileController(const Paths &paths)
    : settingsDirectory_(paths.settingsDirectory)
    , profilesDirectory_(combinePath(paths.settingsDirectory, "profiles"))
    , statePath_(combinePath(this->profilesDirectory_, STATE_FILENAME))
{
}

ProfileController::~ProfileController() = default;

void ProfileController::initialize(const Args &args)
{
    assertInGuiThread();

    if (args.isAnyEmbed() || args.dontSaveSettings || args.dontLoadMainWindow ||
        !args.customChannels.empty())
    {
        qCInfo(chatterinoProfiles)
            << "Profiles are disabled (embed, custom channels or settings "
               "aren't saved)";
        return;
    }

    if (!QDir().mkpath(this->profilesDirectory_))
    {
        qCWarning(chatterinoProfiles)
            << "Profiles are disabled: can't create" << this->profilesDirectory_;
        return;
    }

    auto current = getApp()->getAccounts()->twitch.getCurrent();
    const auto currentID = accountID(current);
    const auto currentLogin = accountLogin(current);

    if (!this->readState())
    {
        // First start with profiles: the current layout becomes the layout
        // of the current account.
        qCInfo(chatterinoProfiles) << "First start with profiles";
        this->backupBeforeFirstMigration();
        this->active_.clear();
        if (isSafeID(currentID))
        {
            this->adoptCurrentLayout(currentID, currentLogin);
        }
        this->writeState();
    }

    this->enabled_ = true;

    if (this->pending_)
    {
        // Leafyrino stopped in the middle of a switch.
        auto pending = *this->pending_;
        this->pending_.reset();
        qCWarning(chatterinoProfiles)
            << "Unfinished profile switch from" << pending.from << "to"
            << pending.to << "at stage" << pending.stage;

        if (pending.stage == u"saving" || !isSafeID(pending.to))
        {
            // The old layout might not be saved completely, but
            // window-layout.json wasn't touched yet - it still belongs to
            // the old profile.
            this->active_ = isSafeID(pending.from) ? pending.from : QString{};
            this->writeState();
        }
        else
        {
            // The old layout was saved already. window-layout.json might
            // belong to either profile, so load the new profile again
            // (without saving the current windows anywhere).
            this->switchProfile({}, pending.to, {});
        }
    }

    this->signalHolder_.managedConnect(
        getApp()->getAccounts()->twitch.currentUserWillChange,
        [this](const std::shared_ptr<TwitchAccount> &oldAccount,
               const std::shared_ptr<TwitchAccount> &newAccount) {
            this->onAccountWillChange(oldAccount, newAccount);
        });

    // The account might have been changed while profiles weren't running
    // (older build, edited settings, crash during a switch).
    if (isSafeID(currentID) && currentID != this->active_)
    {
        if (this->active_.isEmpty())
        {
            this->adoptCurrentLayout(currentID, currentLogin);
            this->writeState();
        }
        else
        {
            qCInfo(chatterinoProfiles)
                << "Current account" << currentLogin
                << "doesn't match the active profile" << this->active_;
            this->switchProfile(this->active_, currentID, currentLogin);
        }
    }

    qCInfo(chatterinoProfiles) << "Active profile:" << this->active_;
}

bool ProfileController::isEnabled() const
{
    return this->enabled_;
}

const QString &ProfileController::activeProfileID() const
{
    return this->active_;
}

QString ProfileController::profileDirectory(const QString &userID) const
{
    return combinePath(this->profilesDirectory_, userID);
}

void ProfileController::saveActiveProfile()
{
    if (!this->enabled_ || !isSafeID(this->active_))
    {
        return;
    }
    this->writeCurrentLayout(this->active_);
}

void ProfileController::onAccountWillChange(
    const std::shared_ptr<TwitchAccount> &oldAccount,
    const std::shared_ptr<TwitchAccount> &newAccount)
{
    if (!this->enabled_ || this->switching_ || !oldAccount)
    {
        return;
    }

    const auto newID = accountID(newAccount);

    if (newID.isEmpty())
    {
        // Logging out: the account is removed, the profile (and its tabs)
        // stays active.
        qCDebug(chatterinoProfiles)
            << "Switching to anonymous, keeping profile" << this->active_;
        this->saveActiveProfile();
        return;
    }

    if (!isSafeID(newID))
    {
        qCWarning(chatterinoProfiles)
            << "Ignoring account with unexpected user ID" << newID;
        return;
    }

    if (newID == this->active_)
    {
        // e.g. anonymous -> the account of the active profile
        return;
    }

    if (this->active_.isEmpty())
    {
        // The current layout doesn't belong to any profile yet (only used
        // anonymously so far). If the account already has a profile, use
        // it - otherwise the current layout becomes its layout.
        if (!QFile::exists(this->layoutPath(newID)))
        {
            this->adoptCurrentLayout(newID, accountLogin(newAccount));
            this->writeState();
            return;
        }
    }

    this->switchProfile(this->active_, newID, accountLogin(newAccount));
}

void ProfileController::switchProfile(const QString &fromID,
                                      const QString &toID,
                                      const QString &toLogin)
{
    assertInGuiThread();

    if (this->switching_)
    {
        return;
    }
    this->switching_ = true;
    auto resetSwitching = qScopeGuard([this] {
        this->switching_ = false;
    });

    auto *windows = getApp()->getWindows();

    qCInfo(chatterinoProfiles) << "Switching profile from" << fromID << "to"
                               << toID << toLogin;

    // 1. journal
    this->pending_ = PendingSwitch{
        .from = fromID,
        .to = toID,
        .stage = QStringLiteral("saving"),
    };
    this->writeState();

    // 2. save the layout of the old profile
    if (isSafeID(fromID))
    {
        this->writeCurrentLayout(fromID);
    }

    // 3. load the layout of the new profile (none: an empty main window)
    WindowLayout target;
    const auto targetPath = this->layoutPath(toID);
    if (QFile::exists(targetPath))
    {
        auto loaded = WindowLayout::loadFromFile(targetPath);
        if (loaded)
        {
            target = *std::move(loaded);
        }
        else
        {
            // Keep the broken file around instead of overwriting it later.
            auto brokenPath = targetPath + QStringLiteral(".broken-") +
                              QDateTime::currentDateTime().toString(
                                  QStringLiteral("yyyyMMdd-HHmmss"));
            QFile::rename(targetPath, brokenPath);
            qCWarning(chatterinoProfiles)
                << "Failed to load the layout of profile" << toID << ":"
                << loaded.error() << "- moved it to" << brokenPath;
        }
    }

    // 4. part every channel the new profile doesn't use and pause joins, so
    //    neither account ends up in the chats of the other profile
    this->pending_->stage = QStringLiteral("switching");
    this->writeState();

    auto keep = profiles::twitchChannelsInLayout(target);
    qCDebug(chatterinoProfiles) << "Channels kept:" << keep;
    getApp()->getTwitch()->prepareProfileSwitch(keep);

    // 5. replace all windows and tabs
    windows->replaceLayoutForProfileSwitch(target);

    // 6. window-layout.json now belongs to the new profile
    this->active_ = toID;
    windows->save();

    // 7. done
    this->pending_.reset();
    this->writeProfileMeta(toID, toLogin);
    this->writeState();
}

void ProfileController::adoptCurrentLayout(const QString &userID,
                                           const QString &login)
{
    qCInfo(chatterinoProfiles)
        << "The current layout becomes the layout of" << userID << login;
    this->active_ = userID;
    this->writeCurrentLayout(userID);
    this->writeProfileMeta(userID, login);
}

QString ProfileController::layoutPath(const QString &userID) const
{
    return combinePath(this->profileDirectory(userID), LAYOUT_FILENAME);
}

bool ProfileController::writeCurrentLayout(const QString &userID)
{
    if (!isSafeID(userID))
    {
        return false;
    }

    auto document = getApp()->getWindows()->serializeLayout();
    if (document.object().value("windows").toArray().isEmpty())
    {
        qCWarning(chatterinoProfiles)
            << "Not saving an empty layout for" << userID;
        return false;
    }

    return writeJsonFile(this->layoutPath(userID), document);
}

void ProfileController::writeProfileMeta(const QString &userID,
                                         const QString &login)
{
    if (!isSafeID(userID))
    {
        return;
    }

    const auto path =
        combinePath(this->profileDirectory(userID), PROFILE_FILENAME);

    auto meta = readJsonObject(path).value_or(QJsonObject{});
    meta["version"] = PROFILE_VERSION;
    meta["userID"] = userID;
    if (!login.isEmpty())
    {
        meta["login"] = login;
    }
    if (!meta.contains("createdAt"))
    {
        meta["createdAt"] = nowString();
    }
    meta["updatedAt"] = nowString();

    writeJsonFile(path, QJsonDocument(meta));
}

bool ProfileController::readState()
{
    auto state = readJsonObject(this->statePath_);
    if (!state)
    {
        return false;
    }

    this->active_ = state->value("active").toString();
    if (!this->active_.isEmpty() && !isSafeID(this->active_))
    {
        qCWarning(chatterinoProfiles)
            << "Ignoring invalid active profile" << this->active_;
        this->active_.clear();
    }

    this->pending_.reset();
    auto pending = state->value("switch");
    if (pending.isObject())
    {
        auto obj = pending.toObject();
        this->pending_ = PendingSwitch{
            .from = obj.value("from").toString(),
            .to = obj.value("to").toString(),
            .stage = obj.value("stage").toString(),
        };
    }

    return true;
}

void ProfileController::writeState()
{
    QJsonObject state{
        {"version", STATE_VERSION},
        {"active", this->active_},
    };

    if (this->pending_)
    {
        state["switch"] = QJsonObject{
            {"from", this->pending_->from},
            {"to", this->pending_->to},
            {"stage", this->pending_->stage},
        };
    }
    else
    {
        state["switch"] = QJsonValue::Null;
    }

    writeJsonFile(this->statePath_, QJsonDocument(state));
}

void ProfileController::backupBeforeFirstMigration()
{
    const auto source = combinePath(this->settingsDirectory_, LAYOUT_FILENAME);
    if (!QFile::exists(source))
    {
        return;
    }

    const auto directory = combinePath(
        this->profilesDirectory_,
        QStringLiteral("_premigration-") +
            QDateTime::currentDateTime().toString(
                QStringLiteral("yyyyMMdd-HHmmss")));
    QDir().mkpath(directory);

    if (QFile::copy(source, combinePath(directory, LAYOUT_FILENAME)))
    {
        qCInfo(chatterinoProfiles) << "Backed up the window layout to"
                                   << directory;
    }
    else
    {
        qCWarning(chatterinoProfiles)
            << "Failed to back up the window layout to" << directory;
    }
}

}  // namespace chatterino
