# Profiles (Leafyrino fork)

Every Twitch account is a profile with its own windows, tabs, splits and
popups, and its own highlights, ignores, filters, nicknames, moderation
buttons, external tools, muted channels, logged channels, live
notifications, custom commands and custom user colors. Everything else
(appearance, behavior, user notes, auto-translate) is shared.

- Switching the account switches the profile. Channels of the old profile
  are really left (PART), not hidden.
- Logging out (anonymous) keeps the current profile and its tabs.
- A new account starts with empty tabs and default profile settings.
- Data: `Settings/profiles/<user-id>/` (window-layout.json, settings.json,
  commands.json, user-colors.json), the active profile lives in the normal
  settings files. Before the first migration a backup is written to
  `Settings/profiles/_pre...-<date>/`.

## Profiles dialog

Account menu (the account button) -> **Profiles**:

- **Copy to...**: copies the chosen parts of the selected profile into
  another one. Tabs are off by default (they replace the target's windows).
- **Export... / Import...**: a `.json` file. Tokens and other secrets are
  never exported.
- **Delete**: only for profiles whose account was removed.

## Lua API

```lua
c2.profiles.enabled()          -- boolean
c2.profiles.current()          -- {id, login, active, has_account, has_data} | nil
c2.profiles.list()             -- array of the above
c2.profiles.on_changed(function(old_id, new_id) end)
c2.profiles.on_updated(function(id) end)
c2.on_account_changed(function(account) end)

local nb = c2.windows.main_window.notebook
local page = nb:add_page(true)  -- new tab, selected
page.title = "Mods"
page:add_split("forsen")
nb:select_page(page)
nb:remove_page(page)            -- closes the tab, channels are left
```
