#include "NativeMenuState.h"
#include "mc/client/gui/VisibilityFlag.h"
#include "mc/client/gui/controls/UIControl.h"
#include "mc/client/gui/controls/VisualTree.h"
#include "mc/client/gui/screens/FocusManager.h"
#include "mc/client/gui/screens/ScreenView.h"
#include <algorithm>
#include <cmath>

namespace sle::client {
namespace {
// Start screen rows removed from the home menu (Realms and Marketplace).
// start_screen.json: main_buttons_panel/stacked_rows/{realms,store}.
bool hiddenStartRow(UIControl& c) {
    auto const& name = c.mName.get();
    if (name != "realms" && name != "store") return false;
    auto parent = c.mParent.lock();
    return parent && parent->mName.get() == "stacked_rows";
}
void hideTree(UIControl& c, int depth) {
    if (depth > 64) return;
    c.mVisible = ui::VisibilityFlag::None;
    c.mIsVisibleInTree = false;
    c.mEnabled = false;
    c.mAllAncestorsEnabled = false;
    for (auto const& child : c.mChildren.get()) if (child) hideTree(*child, depth+1);
}
void markPositionDirty(UIControl& c, int depth) {
    if (depth > 64) return;
    c.mCachedPositionDirty = true;
    for (auto const& child : c.mChildren.get()) if (child) markPositionDirty(*child, depth+1);
}
// The stack panel keeps the space of rows hidden at runtime (no relayout is
// triggered), which leaves the remaining buttons too high. The "server" entry
// is drawn one row above Play, so it takes the place of one hidden row: move
// the visible rows down so they end one row (reserve) above the panel bottom.
// Idempotent: once shifted, the gap is zero.
void closeHiddenGap(UIControl& stack, float reserve) {
    float const stackHeight = stack.mSize->y - reserve;
    float lastBottom = 0.0f;
    bool anyVisible = false;
    for (auto const& child : stack.mChildren.get()) {
        if (!child || !child->mIsVisibleInTree || child->mVisible == ui::VisibilityFlag::None) continue;
        anyVisible = true;
        lastBottom = std::max(lastBottom, child->mParentRelativePosition->y + child->mSize->y);
    }
    float const gap = stackHeight - lastBottom;
    if (!anyVisible || !(gap > 0.5f) || !(stackHeight > 0.0f) || gap > stackHeight) return;
    for (auto const& child : stack.mChildren.get()) {
        if (!child || !child->mIsVisibleInTree || child->mVisible == ui::VisibilityFlag::None) continue;
        child->mParentRelativePosition->y += gap;
        markPositionDirty(*child, 0);
    }
}
void visit(std::shared_ptr<UIControl> const& c, bool parentVisible, int depth, NativeMenuState& result) {
    if (!c || depth > 128) return;
    if (hiddenStartRow(*c)) { hideTree(*c, 0); return; }
    if (c->mName.get() == "stacked_rows") {
        bool hidRow = false;
        float rowHeight = 0.0f;
        for (auto const& child : c->mChildren.get())
            if (child && hiddenStartRow(*child)) {
                hideTree(*child, 0);
                hidRow = true;
                rowHeight = std::max(rowHeight, child->mSize->y);
            }
        if (hidRow) closeHiddenGap(*c, rowHeight);
    }
    bool const visible = parentVisible && c->mIsVisibleInTree;
    if (!visible) return;
    auto const& name = c->mName.get();
    // ui_common.screen_panel.popup_dialog_factory creates these controls INSIDE
    // start_screen. The screen name and scene stack do not change when shown.
    if (vanilla::isInlineModal(name)) {
        result.modalVisible = true;
        result.modalName = name;
    }
    if (name == "play_button") {
        auto const size = c->mSize.get();
        if (size.x > 0 && size.y > 0 && c->mAlpha > 0.0f) {
            if (c->mCachedPositionDirty) c->_setCachedPosition();
            auto const pos = c->mCachedPosition.get();
            if (std::isfinite(pos.x) && std::isfinite(pos.y)) {
                result.playVisible = true;
                result.play = {pos.x,pos.y,pos.x+size.x,pos.y+size.y};
                if (auto row = c->mParent.lock(); row && row->mSize->y >= size.y)
                    result.rowStep = row->mSize->y;
            }
        }
    }
    for (auto const& child : c->mChildren.get()) visit(child, visible, depth+1, result);
}
bool popupAncestor(std::shared_ptr<UIControl> c) {
    for (int depth=0; c && depth<128; ++depth, c=c->mParent.lock()) {
        if (!c->mIsVisibleInTree) return false;
        auto const& name = c->mName.get();
        if (vanilla::isInlineModal(name) || name == "popup_dialog_factory") return true;
    }
    return false;
}
}
std::shared_ptr<UIControl> menuRoot(ScreenView& view) {
    return view.mVisualTree ? view.mVisualTree->mRootControl : nullptr;
}
NativeMenuState inspectMenuTree(std::shared_ptr<UIControl> const& root) {
    NativeMenuState result;
    visit(root, true, 0, result);
    return result;
}
NativeMenuState inspectMenu(ScreenView& view) {
    auto result = inspectMenuTree(menuRoot(view));
    if (view.mFocusManager) {
        if (auto modal=view.mFocusManager->mCurrentModalRoot.lock(); modal && popupAncestor(modal)) {
            result.focusModal = true;
            if (result.modalName.empty()) result.modalName=modal->mName.get();
        }
    }
    return result;
}
}
