// AutoFarm/theme.cpp
#include "theme.h"
#include "imgui/imgui.h"

void SetupModernTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    
    // Dark colors similar to modified Dracula theme
    ImVec4* colors = style.Colors;
    
    // Backgrounds
    colors[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.07f, 0.09f, 0.94f);        // #12131A
    colors[ImGuiCol_ChildBg] = ImVec4(0.09f, 0.09f, 0.12f, 1.00f);         // #1D1F2A
    colors[ImGuiCol_PopupBg] = ImVec4(0.07f, 0.07f, 0.09f, 0.94f);         // #12131A
    colors[ImGuiCol_FrameBg] = ImVec4(0.11f, 0.11f, 0.15f, 1.00f);         // #252733
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f);  // #3A3F5A
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.20f, 0.25f, 1.00f);   // Slightly darker
    
    // Texts
    colors[ImGuiCol_Text] = ImVec4(0.69f, 0.69f, 0.69f, 1.00f);            // #B0B0B0
    colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);    // Slightly darker
    
    // Buttons
    colors[ImGuiCol_Button] = ImVec4(0.11f, 0.11f, 0.15f, 1.00f);          // #252733
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f);   // #3A3F5A
    colors[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.20f, 0.25f, 1.00f);    // Slightly darker
    
    // Primary buttons (like Save)
    colors[ImGuiCol_Separator] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f);       // #3A3F5A
    colors[ImGuiCol_SeparatorHovered] = ImVec4(0.20f, 0.20f, 0.25f, 1.00f); // Slightly darker
    colors[ImGuiCol_SeparatorActive] = ImVec4(0.25f, 0.25f, 0.30f, 1.00f); // Slightly darker
    
    // Headers
    colors[ImGuiCol_Header] = ImVec4(0.11f, 0.11f, 0.15f, 0.31f);          // #252733
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.15f, 0.15f, 0.20f, 0.41f);   // #3A3F5A
    colors[ImGuiCol_HeaderActive] = ImVec4(0.20f, 0.20f, 0.25f, 0.51f);    // Slightly darker
    
    // Sliders
    colors[ImGuiCol_SliderGrab] = ImVec4(0.48f, 0.32f, 0.75f, 1.00f);      // #7A52C0
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.84f, 0.45f, 0.71f, 1.00f); // #D672B6
    
    // Checkboxes
    colors[ImGuiCol_CheckMark] = ImVec4(0.48f, 0.32f, 0.75f, 1.00f);       // #7A52C0
    
    // Titles
    colors[ImGuiCol_TitleBg] = ImVec4(0.09f, 0.09f, 0.12f, 1.00f);         // #1D1F2A
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.11f, 0.11f, 0.15f, 1.00f);   // #252733
    colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.07f, 0.07f, 0.09f, 0.51f); // #12131A
    
    // Scrollbars
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.09f, 0.09f, 0.12f, 1.00f);     // #1D1F2A
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.11f, 0.11f, 0.15f, 1.00f);   // #252733
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f); // #3A3F5A
    colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.20f, 0.20f, 0.25f, 1.00f); // Slightly darker
    
    // Borders
    colors[ImGuiCol_Border] = ImVec4(0.15f, 0.15f, 0.20f, 0.50f);          // #3A3F5A
    colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    
    // Design settings (remain the same)
    style.WindowPadding = ImVec2(12.0f, 12.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.CellPadding = ImVec2(8.0f, 4.0f);
    style.ItemSpacing = ImVec2(10.0f, 6.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.TouchExtraPadding = ImVec2(0.0f, 0.0f);
    style.IndentSpacing = 20.0f;
    style.ScrollbarSize = 14.0f;
    style.GrabMinSize = 12.0f;
    
    // Rounded corners (remain the same)
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 4.0f;
    
    // Borders (remain the same)
    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.TabBorderSize = 0.0f;
    
    // Alignment (remain the same)
    style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
    style.WindowMenuButtonPosition = ImGuiDir_Right;
    style.ColorButtonPosition = ImGuiDir_Right;
    style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
    style.SelectableTextAlign = ImVec2(0.0f, 0.0f);
    
    // Safe area (remain the same)
    style.DisplaySafeAreaPadding = ImVec2(3.0f, 3.0f);
}
