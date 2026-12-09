// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/profiles/ProfileLayout.hpp"

#include "common/Channel.hpp"
#include "common/WindowDescriptors.hpp"
#include "util/MultiChannel.hpp"
#include "util/QMagicEnumTagged.hpp"
#include "util/Twitch.hpp"

#include <variant>

namespace {

using namespace chatterino;

void addChannelsOfSplit(const SplitDescriptor &split, QSet<QString> &out)
{
    if (split.anonymous_)
    {
        return;
    }

    // Mirrors SplitDescriptor::decodeChannel: unknown types are Twitch
    // channels.
    auto type =
        qmagicenum::SerializedName::enumCast<Channel::Type>(split.type_);

    if (!type || *type == Channel::Type::Twitch)
    {
        auto name = cleanChannelName(split.channelName_.trimmed());
        if (!name.isEmpty())
        {
            out.insert(name);
        }
        return;
    }

    if (*type == Channel::Type::Multi)
    {
        for (const auto &child : split.children)
        {
            auto spec = MultiChannel::Spec::fromDescriptor(child);
            if (spec && spec->platform == MultiChannel::Platform::Twitch)
            {
                auto name = cleanChannelName(spec->name.trimmed());
                if (!name.isEmpty())
                {
                    out.insert(name);
                }
            }
        }
    }
}

void addChannelsOfNode(const NodeDescriptor &node, QSet<QString> &out)
{
    if (const auto *split = std::get_if<SplitNodeDescriptor>(&node))
    {
        addChannelsOfSplit(*split, out);
        return;
    }

    if (const auto *container = std::get_if<ContainerNodeDescriptor>(&node))
    {
        for (const auto &item : container->items_)
        {
            addChannelsOfNode(item, out);
        }
    }
}

}  // namespace

namespace chatterino::profiles {

QSet<QString> twitchChannelsInLayout(const WindowLayout &layout)
{
    QSet<QString> channels;

    for (const auto &window : layout.windows_)
    {
        for (const auto &tab : window.tabs_)
        {
            if (tab.rootNode_)
            {
                addChannelsOfNode(*tab.rootNode_, channels);
            }
        }
    }

    return channels;
}

}  // namespace chatterino::profiles
