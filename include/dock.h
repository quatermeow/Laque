#pragma once

#include "context.h"
#include "widgets.h"
#include <functional>
#include <string>
#include <vector>

namespace laque {

class App;

enum class DockSide : u8 {
    Center,
    Left,
    Right,
    Top,
    Bottom,
};

struct DockTab {
    std::string id;
    std::string title;
    Icon icon = Icon::None;
    bool closable = false;
};

struct DockNode {
    u32 id = 0;
    bool isSplit = false;
    bool vertical = false;
    f32 ratio = 0.5f;
    u32 a = 0;
    u32 b = 0;
    u32 activeTab = 0;
    std::vector<DockTab> tabs;
    Rect lastRect = {};
};

struct DetachedDockTab {
    DockTab tab;
    u32 windowId = 0xFFFFFFFFu;
};

struct DockSpace {
    std::vector<DockNode> nodes;
    std::vector<DetachedDockTab> detached;
    u32 root = 0;
    u32 nextId = 1;
    u32 draggingFromNode = 0;
    u32 draggingTabIdx = 0;
    bool dragging = false;
    DockTab dragTab{};
    u32 hoverDropNode = 0;
    DockSide hoverDropSide = DockSide::Center;
    std::string lastClosedTab;
    bool wantDetach = false;
    u32 detachFromNode = 0;
    u32 detachTabIdx = 0;

    DockSpace();
    void reset(Str defaultTabId = {}, Str defaultTitle = {}, Icon icon = Icon::None);
    u32 findNode(u32 id) const;
    DockNode* getNode(u32 id);
    const DockNode* getNode(u32 id) const;

    u32 split(u32 leafId, DockSide side, f32 ratio = 0.35f);
    void addTab(u32 leafId, Str id, Str title, Icon icon = Icon::None, bool closable = false);
    bool removeTab(u32 leafId, u32 tabIdx);
    void moveTab(u32 fromLeaf, u32 tabIdx, u32 toLeaf, DockSide side);

    u32 detachTab(App& app, u32 leafId, u32 tabIdx, const std::function<void(Context&, Str tabId)>& drawTab);
    void redockWindow(App& app, u32 windowId, u32 targetLeaf = 0);
    void renderWithWindows(App& app, Str key, const Style& style,
        const std::function<void(Str tabId)>& drawTab,
        const std::function<void(Context&, Str tabId)>& drawDetached = {});

    void render(Context& ui, Str key, const Style& style, const std::function<void(Str tabId)>& drawTab);
    std::string saveLayout() const;
    bool loadLayout(Str data);
};

}
