// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/plugins/api/Profiles.hpp"

#ifdef CHATTERINO_HAVE_PLUGINS

#    include "Application.hpp"
#    include "controllers/plugins/Plugin.hpp"
#    include "controllers/plugins/SignalCallback.hpp"
#    include "controllers/plugins/SolTypes.hpp"
#    include "controllers/profiles/ProfileController.hpp"

#    include <sol/sol.hpp>

namespace {

using namespace chatterino;

sol::table toTable(sol::state_view lua,
                   const ProfileController::ProfileInfo &info)
{
    return lua.create_table_with(
        "id", info.userID, "login", info.login, "active", info.active,
        "has_account", info.hasAccount, "has_data", info.hasData);
}

}  // namespace

namespace chatterino::lua::api {

void createProfiles(sol::table &c2)
{
    auto profiles = c2.create_named("profiles");

    profiles.set_function("enabled", [] {
        return getApp()->getProfiles()->isEnabled();
    });

    profiles.set_function("current", [](sol::this_state state) -> sol::object {
        auto *controller = getApp()->getProfiles();
        for (const auto &info : controller->profiles())
        {
            if (info.active)
            {
                return toTable(state, info);
            }
        }
        return sol::nil;
    });

    profiles.set_function("list", [](sol::this_state state) {
        sol::state_view lua(state);
        auto list = getApp()->getProfiles()->profiles();
        auto tbl = lua.create_table(static_cast<int>(list.size()), 0);
        for (size_t i = 0; i < list.size(); i++)
        {
            tbl[static_cast<int>(i + 1)] = toTable(lua, list[i]);
        }
        return tbl;
    });

    profiles.set_function(
        "on_changed",
        [](ThisPluginState state, sol::main_protected_function cb) {
            return state.plugin()->connections.managedConnect(
                getApp()->getProfiles()->profileChanged,
                [cb = SignalCallback(state.plugin()->weakRef(),
                                     std::move(cb))](const QString &oldID,
                                                     const QString &newID) {
                    if (!cb.owner().strong())
                    {
                        return;
                    }
                    cb(oldID, newID);
                });
        });

    profiles.set_function(
        "on_updated",
        [](ThisPluginState state, sol::main_protected_function cb) {
            return state.plugin()->connections.managedConnect(
                getApp()->getProfiles()->profileUpdated,
                [cb = SignalCallback(state.plugin()->weakRef(),
                                     std::move(cb))](const QString &id) {
                    if (!cb.owner().strong())
                    {
                        return;
                    }
                    cb(id);
                });
        });
}

}  // namespace chatterino::lua::api

#endif
