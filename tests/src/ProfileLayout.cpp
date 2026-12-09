// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "controllers/profiles/ProfileLayout.hpp"

#include "common/WindowDescriptors.hpp"
#include "util/MultiChannel.hpp"
#include "util/QMagicEnum.hpp"
#include "widgets/Window.hpp"

#include "Test.hpp"

using namespace chatterino;

namespace {

SplitNodeDescriptor split(const QString &type, const QString &channel,
                          bool anonymous = false)
{
    SplitNodeDescriptor d;
    d.type_ = type;
    d.channelName_ = channel;
    d.anonymous_ = anonymous;
    return d;
}

TabDescriptor tab(NodeDescriptor root)
{
    TabDescriptor t;
    t.rootNode_ = std::move(root);
    return t;
}

}  // namespace

TEST(ProfileLayout, Empty)
{
    WindowLayout layout;
    ASSERT_TRUE(profiles::twitchChannelsInLayout(layout).isEmpty());
}

TEST(ProfileLayout, CollectsTwitchChannels)
{
    ContainerNodeDescriptor container;
    container.items_.emplace_back(split("twitch", "Forsen"));
    container.items_.emplace_back(split("twitch", "#pajlada"));
    container.items_.emplace_back(split("twitch", "anon", true));
    container.items_.emplace_back(split("kick", "kickchannel"));

    ContainerNodeDescriptor nested;
    nested.items_.emplace_back(split("twitch", "nested"));
    container.items_.emplace_back(std::move(nested));

    SplitNodeDescriptor multi = split("multi", {});
    multi.children.push_back({
        .platform = qmagicenum::enumNameString(MultiChannel::Platform::Twitch),
        .channelName = "MultiChild",
    });
    multi.children.push_back({
        .platform = qmagicenum::enumNameString(MultiChannel::Platform::Kick),
        .channelName = "kickchild",
    });

    WindowDescriptor mainWindow;
    mainWindow.type_ = WindowType::Main;
    mainWindow.tabs_.push_back(tab(std::move(container)));
    mainWindow.tabs_.push_back(tab(std::move(multi)));
    mainWindow.tabs_.push_back(TabDescriptor{});  // empty tab

    WindowDescriptor popup;
    popup.type_ = WindowType::Popup;
    popup.tabs_.push_back(tab(split("twitch", "popupchannel")));

    WindowLayout layout;
    layout.windows_.push_back(std::move(mainWindow));
    layout.windows_.push_back(std::move(popup));

    auto channels = profiles::twitchChannelsInLayout(layout);

    QSet<QString> expected{
        "forsen", "pajlada", "nested", "multichild", "popupchannel",
    };
    ASSERT_EQ(channels, expected);
}
