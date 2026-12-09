// SPDX-FileCopyrightText: 2017 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common/FlagsEnum.hpp"
#include "util/SignalListener.hpp"
#include "widgets/splits/SplitContainer.hpp"

#include <pajlada/settings/settinglistener.hpp>
#include <QJsonArray>
#include <QJsonDocument>
#include <QObject>
#include <QPoint>
#include <QSet>
#include <QTimer>

#include <memory>
#include <optional>
#include <set>
#include <span>

namespace chatterino {

class Settings;
class Args;
class Paths;
class Window;
class ChannelView;
class IndirectChannel;
class Split;

struct SplitDescriptor;
struct SplitNodeDescriptor;
struct ContainerNodeDescriptor;
using NodeDescriptor =
    std::variant<ContainerNodeDescriptor, SplitNodeDescriptor>;

class Channel;
using ChannelPtr = std::shared_ptr<Channel>;
struct Message;
using MessagePtr = std::shared_ptr<const Message>;
class MessageLayout;
class MessageLayoutElement;
class WindowLayout;
struct WindowDescriptor;
class Theme;
class Fonts;
class TrayController;

enum class MessageElementFlag : int64_t;
using MessageElementFlags = FlagsEnum<MessageElementFlag>;
enum class WindowType;

enum class SettingsDialogPreference;
class FramelessEmbedWindow;

class WindowManager final : public QObject
{
    Q_OBJECT

    Theme &themes;
    const Args &appArgs;

public:
    static const QString WINDOW_LAYOUT_FILENAME;

    explicit WindowManager(const Args &appArgs_, const Paths &paths,
                           Settings &settings, Theme &themes_, Fonts &fonts);
    ~WindowManager();

    WindowManager(const WindowManager &) = delete;
    WindowManager(WindowManager &&) = delete;
    WindowManager &operator=(const WindowManager &) = delete;
    WindowManager &operator=(WindowManager &&) = delete;

    static void encodeTab(SplitContainer *tab, bool isSelected,
                          QJsonObject &obj);

    void showSettingsDialog(
        QWidget *parent,
        SettingsDialogPreference preference = SettingsDialogPreference());

    void showAccountSelectPopup(QPoint point);

    void layoutChannelViews(Channel *channel = nullptr);

    void forceLayoutChannelViews();

    void invalidateChannelViewBuffers(Channel *channel = nullptr);

    void repaintVisibleChatWidgets(Channel *channel = nullptr);
    void repaintGifEmotes();

    Window &getMainWindow();

    Window *getLastSelectedWindow() const;

    struct CreateWindowArgs {
        bool show = true;
        QWidget *parent = nullptr;
        std::optional<size_t> popupID;
    };

    Window &createWindow(WindowType type, const CreateWindowArgs &args);

    std::span<Window *const> windows() const;

    Window &openInPopup(ChannelPtr channel);

    void select(Split *split);
    void select(SplitContainer *container);

    void scrollToMessage(const MessagePtr &message);
    void openChannelOrMessageFromTray(const QString &channelName,
                                      const QString &messageId);
    void showMainWindow();
    bool hideMainWindowToTray();
    void notifyTrayHighlight(const Channel *channel, const MessagePtr &message,
                             bool playSound);

    QRect emotePopupBounds() const;
    void setEmotePopupBounds(QRect bounds);

    void initialize();
    void save();
    void closeAll();

    /// Serializes all managed windows (the content of window-layout.json).
    QJsonDocument serializeLayout();

    /// profiles: replaces the current windows with @a layout.
    ///
    /// All windows except the main window are closed, all tabs of the main
    /// window are removed. Then the tabs of the main window of @a layout are
    /// added to the existing main window (its position stays the same) and
    /// the other windows of @a layout are opened.
    /// If @a layout has no main window, the main window gets an empty tab.
    ///
    /// Removed splits are deleted later (deleteLater), so channels that are
    /// in both layouts are reused instead of being recreated.
    void replaceLayoutForProfileSwitch(const WindowLayout &layout);

    int getGeneration() const;
    void incGeneration();

    MessageElementFlags getWordFlags();
    void updateWordTypeMask();

    void sendAlert();

    void queueSave();

    void toggleAllOverlayInertia();

    std::set<QString> getVisibleChannelNames() const;
    QJsonArray getOpenTabSnapshot() const;

    pajlada::Signals::NoArgSignal gifRepaintRequested;

    pajlada::Signals::Signal<Channel *> layoutRequested;

    pajlada::Signals::Signal<Channel *> invalidateBuffersRequested;

    pajlada::Signals::NoArgSignal wordFlagsChanged;

    pajlada::Signals::Signal<Split *> selectSplit;
    pajlada::Signals::Signal<SplitContainer *> selectSplitContainer;
    pajlada::Signals::Signal<const MessagePtr &> scrollToMessageSignal;

    /// This is invoked when a context menu for a message is requested in any
    /// ChannelView. It's primarily used by plugins to add items.
    pajlada::Signals::Signal<const ChannelView &, const MessageLayout &,
                             const MessageLayoutElement *, QMenu &>
        channelViewContextMenuRequested;

private:
    // Load window layout from the window-layout.json file
    ExpectedStr<WindowLayout> loadWindowLayoutFromFile() const;

    void applyWindowLayout(const WindowLayout &layout);

    /// Applies geometry, tabs and state of @a windowData to @a window.
    /// If @a isExistingMainWindow is set, only the tabs are added (the window
    /// is already shown and positioned).
    void applyWindowDescriptor(Window &window,
                               const WindowDescriptor &windowData,
                               bool isExistingMainWindow);

    size_t takePopupID(std::optional<size_t> preferred);
    void closePopup(size_t id);
    void refreshNextPopupID();

    // Contains the full path to the window layout file, e.g. /home/pajlada/.local/share/Chatterino/Settings/window-layout.json
    const QString windowLayoutFilePath;

    bool shuttingDown_ = false;

    QRect emotePopupBounds_;

    std::atomic<int> generation_{0};

    std::vector<Window *> windows_;
    std::vector<Window *> trayHiddenWindows_;

    /// ID to be used for the next popup.
    size_t nextPopupID = 1;
    QSet<size_t> usedPopupIDs;

    std::unique_ptr<FramelessEmbedWindow> framelessEmbedWindow_;
#ifndef Q_OS_MACOS
    std::unique_ptr<TrayController> trayController_;
#endif
    Window *mainWindow_{};
    Window *selectedWindow_{};

    MessageElementFlags wordFlags_{};

    QTimer *saveTimer;

    pajlada::Signals::SignalHolder signalHolder;

    SignalListener updateWordTypeMaskListener;
    SignalListener forceLayoutChannelViewsListener;
    SignalListener layoutChannelViewsListener;
    SignalListener invalidateChannelViewBuffersListener;
    SignalListener repaintVisibleChatWidgetsListener;

    friend class Window;
};

}  // namespace chatterino
