// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#ifdef CHATTERINO_HAVE_PLUGINS

#    include <sol/forward.hpp>

namespace chatterino::lua::api {

/* @lua-fragment

---@class c2.ProfileInfo
---@field id string The Twitch user ID the profile belongs to
---@field login string The login name of the account (may be empty for old profiles)
---@field active boolean `true` for the active profile
---@field has_account boolean `true` if the account is still logged in
---@field has_data boolean `true` if something was saved for this profile already

---Profiles: every Twitch account has its own windows, tabs and settings
---(highlights, ignores, filters, nicknames, commands, ...).
c2.profiles = {}

---Returns `true` if profiles are enabled (they're off for embedded and
---non-saving instances).
---@return boolean
function c2.profiles.enabled() end

---Returns the active profile, or `nil` if no account has been used yet.
---@return c2.ProfileInfo|nil
function c2.profiles.current() end

---Returns all profiles, sorted by login.
---@return c2.ProfileInfo[]
function c2.profiles.list() end

---Registers a callback that runs after the active profile changed. At this
---point the windows and tabs of the new profile are open.
---@param cb fun(old_id: string, new_id: string)
---@return c2.ConnectionHandle
function c2.profiles.on_changed(cb) end

---Registers a callback that runs after the data of a profile was changed
---(copied, imported or deleted in the Profiles dialog).
---@param cb fun(id: string)
---@return c2.ConnectionHandle
function c2.profiles.on_updated(cb) end
*/
void createProfiles(sol::table &c2);

}  // namespace chatterino::lua::api

#endif
