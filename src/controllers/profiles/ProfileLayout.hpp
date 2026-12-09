// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <QSet>
#include <QString>

namespace chatterino {

class WindowLayout;

namespace profiles {

/// Returns the (lowercase) names of all Twitch channels that the splits of
/// @a layout join through the authenticated read connection.
///
/// Anonymous splits, special channels (mentions, whispers, ...) and channels
/// of other platforms are ignored. Children of multi-channel splits are
/// included.
QSet<QString> twitchChannelsInLayout(const WindowLayout &layout);

}  // namespace profiles

}  // namespace chatterino
