// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <imgui.h>
#include <imgui_internal.h>

namespace MM3D {
// Controller navigation between the page list on the left and the open page on the
// right: A (or Right) on a page steps into it, B steps back to the list.
struct MenuNav {
    static constexpr int Pages = 16;
    ImGuiID ids[Pages]{};
    ImGuiWindow* content{};
    bool enter_content{}, focus_list{};

    static bool Busy() {
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        return g.OpenPopupStack.Size > 0 || g.ActiveId != 0;
    }
    // The page entry under the controller cursor, or -1.
    int PageAtCursor() const {
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        for (int i = 0; i < Pages; ++i)
            if (ids[i] && g.NavId == ids[i] && g.NavWindow != content)
                return i;
        return -1;
    }
    bool InContent() const {
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        return content && g.NavWindow == content;
    }
    // Inside a panel nested in the page; ImGui itself steps out of it.
    bool InNested() const {
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        if (!content || !g.NavWindow || g.NavWindow == content)
            return false;
        for (const ImGuiWindow* w = g.NavWindow; w; w = w->ParentWindow)
            if (w == content)
                return true;
        return false;
    }
    // The cursor rests on the frame of the right panel without being inside it.
    bool OnContentFrame() const {
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        return content && g.NavWindow != content && g.NavId && g.NavId == content->ChildId;
    }
    // Call right after a page entry was submitted.
    void Entry(int index, bool current) {
        ids[index] = ImGui::GetItemID();
        if (!focus_list || !current)
            return;
        focus_list = false;
        auto* window = ImGui::GetCurrentWindow();
        ImGui::FocusWindow(window);
        ImGui::SetFocusID(ids[index], window);
        ImGui::GetCurrentContext()->NavCursorVisible = true;
    }
    // Call at the start of the right panel, before its items.
    void Content() {
        content = ImGui::GetCurrentWindow();
        if (!enter_content)
            return;
        enter_content = false;
        ImGui::FocusWindow(content);
        ImGui::NavInitWindow(content, true);
        ImGui::GetCurrentContext()->NavCursorVisible = true;
    }
};
} // namespace MM3D
