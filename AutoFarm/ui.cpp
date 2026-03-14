// AutoFarm/ui.cpp
#include "ui.h"
#include "trove_control.h"
#include "list_manager.h"
#include "imgui/imgui.h"
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <cctype>
#include <cstring>
#include <unordered_map>

#include <windows.h>

// Basic variables
static bool  g_bypass   = true;
static bool  g_noclip   = true;
static bool  g_autoAtk  = true;
static char  g_attackInt[32] = "300|1000";

// Follow settings
static bool  g_followBoss = true;
static bool  g_followMap  = true;
static int   g_followSpeed= 50;
static int   g_followFreq = 50;

// Aim settings
static bool  g_aimBoss   = true;
static bool  g_aimNormal = false;
static int   g_aimRange  = 45;
static int   g_aimFreq   = 50;

// Process selection
static std::vector<Trove::ProcessEntry> g_procList;
static int g_procIndex = -1;
static double g_lastProcRefresh = 0.0;

static void RefreshProcessList() {
    g_procList = Trove::list_processes();

    // Keep selection if possible
    const uint32_t cur = Trove::current_pid();
    g_procIndex = -1;
    for (int i = 0; i < (int)g_procList.size(); ++i) {
        if (g_procList[i].pid == cur) {
            g_procIndex = i;
            break;
        }
    }

    // If not attached yet and there is exactly one process, auto-select it
    if (g_procIndex == -1 && g_procList.size() == 1) {
        g_procIndex = 0;
        Trove::select_process(g_procList[0].pid);
    }
}

// Function to check initialization
static bool CheckInitialization() {
    static bool initialized = false;
    static bool checking = false;
    static uint32_t lastPid = 0;

    // If PID changed (user selected another process), re-run initialization.
    const uint32_t curPid = Trove::current_pid();
    if (curPid != lastPid) {
        initialized = false;
        lastPid = curPid;
    }

    if (initialized) return true;
    if (checking) return false;

    checking = true;

    // Attempt to initialize PID
    if (Trove::check_and_initialize()) {
        initialized = true;
        checking = false;
        return true;
    }

    checking = false;
    return false;
}

static void ApplyBasics(){
    if (!CheckInitialization()) {
        return;
    }

    Trove::set_bypass(g_bypass);
    Trove::set_noclip(g_noclip);

    // Only if Auto Attack is enabled
    if (g_autoAtk) {
        Trove::set_autoattack(true, g_attackInt[0]? g_attackInt : "300|1000");
    } else {
        Trove::set_autoattack(false, "0|0");
    }
}

// New function: Automatically enable all features
static void EnableAllFeatures() {
    // Enable all basic features
    g_bypass = true;
    g_noclip = true;
    g_autoAtk = true;

    // Apply settings immediately
    ApplyBasics();
}

// -----------------------------------------------------------------------------
// Hotkey system (supports multi-key combos like CTRL+1)
// Hotkeys are configured/saved by ListManager (autofarm_config.txt)
// -----------------------------------------------------------------------------
namespace {
    struct HotkeyCombo {
        std::string text;
        std::vector<int> keys;
        bool wasDown = false;
    };

    static std::vector<std::string> split_plus(const std::string& s) {
        std::vector<std::string> out;
        std::string cur;
        for (char ch : s) {
            if (ch == '+') {
                if (!cur.empty()) out.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(ch);
            }
        }
        if (!cur.empty()) out.push_back(cur);
        return out;
    }

    static std::string trim_copy(const std::string& s) {
        size_t a = 0;
        while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) a++;
        size_t b = s.size();
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
        return s.substr(a, b - a);
    }

    static std::string upper_copy(std::string s) {
        for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }

    static bool token_to_vk(const std::string& token, int& outVk) {
        static const std::unordered_map<std::string, int> map = {
            {"CTRL", VK_CONTROL}, {"CONTROL", VK_CONTROL},
            {"SHIFT", VK_SHIFT},
            {"ALT", VK_MENU},
            {"WIN", VK_LWIN}, {"LWIN", VK_LWIN}, {"RWIN", VK_RWIN},
            {"TAB", VK_TAB}, {"SPACE", VK_SPACE},
            {"INS", VK_INSERT}, {"INSERT", VK_INSERT},
            {"DEL", VK_DELETE}, {"DELETE", VK_DELETE},
            {"HOME", VK_HOME}, {"END", VK_END},
            {"PGUP", VK_PRIOR}, {"PAGEUP", VK_PRIOR},
            {"PGDN", VK_NEXT}, {"PAGEDOWN", VK_NEXT},
            {"UP", VK_UP}, {"DOWN", VK_DOWN}, {"LEFT", VK_LEFT}, {"RIGHT", VK_RIGHT},
            {"ESC", VK_ESCAPE}, {"ESCAPE", VK_ESCAPE},
        };

        const std::string t = upper_copy(trim_copy(token));
        if (t.empty()) return false;

        auto it = map.find(t);
        if (it != map.end()) {
            outVk = it->second;
            return true;
        }

        // Single letter or digit
        if (t.size() == 1) {
            const char c = t[0];
            if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
                outVk = static_cast<int>(c);
                return true;
            }
        }

        // Function keys (F1..F24)
        if (t.size() >= 2 && t[0] == 'F') {
            int num = 0;
            try { num = std::stoi(t.substr(1)); } catch (...) { num = 0; }
            if (num >= 1 && num <= 24) {
                outVk = VK_F1 + (num - 1);
                return true;
            }
        }

        return false;
    }

    static void parse_combo(HotkeyCombo& combo, const std::string& text) {
        combo.text = text;
        combo.keys.clear();

        const auto parts = split_plus(text);
        for (const auto& p : parts) {
            int vk = 0;
            if (token_to_vk(p, vk)) {
                combo.keys.push_back(vk);
            }
        }
    }

    static bool is_vk_down(int vk) {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    static bool is_combo_down(const HotkeyCombo& c) {
        if (c.keys.empty()) return false;
        for (int vk : c.keys) {
            if (!is_vk_down(vk)) return false;
        }
        return true;
    }

    static void reset_combo_state(HotkeyCombo& c) {
        c.wasDown = false;
    }

    static void update_hotkeys(bool isInitialized) {
        if (!ListManager::IsHotkeysEnabled()) return;

        static HotkeyCombo followCombo;
        static HotkeyCombo aimCombo;
        static std::string lastFollowText;
        static std::string lastAimText;
        static uint32_t lastPid = 0;

        // Reset edge detection on process change
        const uint32_t curPid = Trove::current_pid();
        if (curPid != lastPid) {
            reset_combo_state(followCombo);
            reset_combo_state(aimCombo);
            lastPid = curPid;
        }

        const std::string followText = ListManager::GetFollowHotkeyText();
        const std::string aimText = ListManager::GetAimHotkeyText();

        if (followText != lastFollowText) {
            parse_combo(followCombo, followText);
            reset_combo_state(followCombo);
            lastFollowText = followText;
        }

        if (aimText != lastAimText) {
            parse_combo(aimCombo, aimText);
            reset_combo_state(aimCombo);
            lastAimText = aimText;
        }

        // Follow toggle (rising edge)
        const bool followDown = is_combo_down(followCombo);
        if (followDown && !followCombo.wasDown) {
            if (isInitialized) {
                if (Trove::is_follow_running()) {
                    Trove::stop_follow();
                } else {
                    EnableAllFeatures(); // same behavior as the Follow button
                    Trove::start_follow(g_followBoss, g_followMap, g_followSpeed, g_followFreq);
                }
            }
        }
        followCombo.wasDown = followDown;

        // Aim toggle (rising edge)
        const bool aimDown = is_combo_down(aimCombo);
        if (aimDown && !aimCombo.wasDown) {
            if (isInitialized) {
                if (Trove::is_aim_running()) {
                    Trove::stop_autoaim();
                } else {
                    // Keep the same behavior as the Aim button (does NOT force-enable basics)
                    Trove::start_autoaim(g_aimBoss, g_aimNormal, g_aimRange, g_aimFreq);
                }
            }
        }
        aimCombo.wasDown = aimDown;
    }
}

void DrawUI(){
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(vp->WorkSize, ImGuiCond_Always);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize |
                           ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoCollapse |
                           ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_NoTitleBar;

    ImGui::Begin("AutoFarm UI", nullptr, flags);

    // Load list system config once (hotkeys are stored there too)
    static bool s_loadedListConfig = false;
    if (!s_loadedListConfig) {
        ListManager::LoadLists();
        s_loadedListConfig = true;
    }

    // Header
    ImGui::BeginTable("HeaderTable", 2, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();

    ImGui::TableSetColumnIndex(0);
    ImGui::TextColored(ImVec4(0.2f, 0.7f, 1.0f, 1.0f), "Auto farm by FAISAL32");
    ImGui::TableSetColumnIndex(1);
    if (Trove::is_follow_running() || Trove::is_aim_running()) {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "ACTIVE");
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "IDLE");
    }
    ImGui::EndTable();
    ImGui::Separator();

    // -----------------------------------------------------------------
    // Process selector
    // -----------------------------------------------------------------
    const double now = ImGui::GetTime();
    if (g_procList.empty() || (now - g_lastProcRefresh) > 1.0) {
        RefreshProcessList();
        g_lastProcRefresh = now;
    }

    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "Select Process");
    ImGui::SameLine();
    if (ImGui::SmallButton("Refresh")) {
        RefreshProcessList();
        g_lastProcRefresh = ImGui::GetTime();
    }

    std::string preview = "No process";
    if (g_procIndex >= 0 && g_procIndex < (int)g_procList.size()) {
        preview = std::to_string(g_procList[g_procIndex].pid) + " - " + g_procList[g_procIndex].playerName;
    }

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##process_combo", preview.c_str())) {
        for (int i = 0; i < (int)g_procList.size(); ++i) {
            const bool isSelected = (i == g_procIndex);
            const std::string label = std::to_string(g_procList[i].pid) + " - " + g_procList[i].playerName;
            if (ImGui::Selectable(label.c_str(), isSelected)) {
                g_procIndex = i;
                Trove::select_process(g_procList[i].pid);
                //ApplyBasics();
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    if (g_procList.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "No Trove.exe process found");
    }

    ImGui::Separator();

    // Display initialization status
    bool isInitialized = CheckInitialization();
    if (!isInitialized) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "❌ Cannot find Trove.exe! Make sure game is running.");
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Please ensure:");
        ImGui::BulletText("Trove game is running");
        ImGui::BulletText("Running as administrator");
        ImGui::BulletText("No antivirus blocking");
        ImGui::Separator();
    } else {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "✅ Game connected successfully");
        ImGui::Separator();
    }

    // Use resizable and draggable columns
    ImGui::BeginTable("MainLayout", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable);
    ImGui::TableNextRow();

    // First column - Basic features and buttons
    ImGui::TableSetColumnIndex(0);
    ImGui::PushItemWidth(-1);

    // Basic features
    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "Basic Features");
    ImGui::BeginTable("BasicsTable", 2, ImGuiTableFlags_SizingStretchSame);

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    if (ImGui::Checkbox("Bypass", &g_bypass)) {
        ApplyBasics();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Bypass game restrictions and checks");
    }

    ImGui::TableSetColumnIndex(1);
    if (ImGui::Checkbox("NoClip", &g_noclip)) {
        ApplyBasics();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Walk through walls and obstacles");
    }

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    if (ImGui::Checkbox("Auto Attack", &g_autoAtk)) {
        ApplyBasics();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Automatically attack targets");
    }

    ImGui::TableSetColumnIndex(1);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("Interval", g_attackInt, IM_ARRAYSIZE(g_attackInt))) {
        ApplyBasics();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Format: min|max milliseconds\nExample: 300|1000\nMinimum and maximum delay between attacks");
    }

    ImGui::EndTable();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // -----------------------------------------------------------------
    // Hotkeys (Main UI)
    // Stored in the same config file as List System (autofarm_config.txt)
    // -----------------------------------------------------------------
    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "Hotkeys");
    ImGui::TextDisabled("Examples: CTRL+1   ALT+F   SHIFT+F1");

    bool hkEnabled = ListManager::IsHotkeysEnabled();
    if (ImGui::Checkbox("Enable Hotkeys", &hkEnabled)) {
        ListManager::SetHotkeysEnabled(hkEnabled);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable/Disable global hotkeys");
    }

    static char followBuf[64] = {0};
    static char aimBuf[64] = {0};
    static bool buffersInit = false;
    if (!buffersInit) {
        std::strncpy(followBuf, ListManager::GetFollowHotkeyText().c_str(), sizeof(followBuf) - 1);
        std::strncpy(aimBuf, ListManager::GetAimHotkeyText().c_str(), sizeof(aimBuf) - 1);
        buffersInit = true;
    }

    ImGui::BeginTable("HotkeysMainTable", 2, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();

    ImGui::TableSetColumnIndex(0);
    ImGui::Text("Follow Toggle");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##FollowHotkeyMain", followBuf, IM_ARRAYSIZE(followBuf))) {
        ListManager::SetFollowHotkeyText(followBuf);
    }

    ImGui::TableSetColumnIndex(1);
    ImGui::Text("Auto Aim Toggle");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##AimHotkeyMain", aimBuf, IM_ARRAYSIZE(aimBuf))) {
        ListManager::SetAimHotkeyText(aimBuf);
    }

    ImGui::EndTable();

    if (ImGui::Button("Save Hotkeys", ImVec2(-1, 30))) {
        ListManager::SaveLists(); // hotkeys are saved under [Settings]
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Boss detection system
    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "Boss Detection");
    ImGui::Text("Detection Method:");

    ImGui::BeginTable("DetectionMode", 2, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();

    ImGui::TableSetColumnIndex(0);
    if (ImGui::RadioButton("Level-based", g_bossDetectionMode == BossDetectionMode::LEVEL_BASED)) {
        Trove::set_boss_detection_mode(BossDetectionMode::LEVEL_BASED);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Traditional boss detection:\n- Entity level >= 4\n- OR entity name contains 'boss'");
    }

    ImGui::TableSetColumnIndex(1);
    if (ImGui::RadioButton("Scale-based", g_bossDetectionMode == BossDetectionMode::SCALE_BASED)) {
        Trove::set_boss_detection_mode(BossDetectionMode::SCALE_BASED);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Advanced boss detection using scale values\nMore accurate and reliable");
    }

    ImGui::EndTable();

    // Display current status
    ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.2f, 1.0f), "Current: %s",
                      g_bossDetectionMode == BossDetectionMode::LEVEL_BASED ? "Level-based" : "Scale-based");

    if (g_bossDetectionMode == BossDetectionMode::SCALE_BASED) {
        ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "✓ Scale-based detection active");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Follow settings
    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "Follow Settings");
    ImGui::BeginTable("FollowTable", 2, ImGuiTableFlags_SizingStretchSame);

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::Checkbox("Follow Boss", &g_followBoss);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Follow boss-type targets");
    }

    ImGui::TableSetColumnIndex(1);
    ImGui::Checkbox("Map Scan", &g_followMap);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Scan entire map for targets");
    }

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    if (ImGui::SliderInt("Speed", &g_followSpeed, 1, 100)) {
        if (Trove::is_follow_running()) {
            Trove::update_follow_settings(g_followBoss, g_followMap, g_followSpeed, g_followFreq);
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Follow movement speed (1-100)");
    }

    ImGui::TableSetColumnIndex(1);
    if (ImGui::SliderInt("Frequency", &g_followFreq, 1, 100)) {
        if (Trove::is_follow_running()) {
            Trove::update_follow_settings(g_followBoss, g_followMap, g_followSpeed, g_followFreq);
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Target update frequency (1-100)");
    }

    ImGui::EndTable();

    // Start/Stop button for follow
    if (!Trove::is_follow_running()) {
        if (ImGui::Button("Start Follow", ImVec2(-1, 35))) {
            if (isInitialized) {
                EnableAllFeatures(); // Enable basic features when starting follow
                Trove::start_follow(g_followBoss, g_followMap, g_followSpeed, g_followFreq);
            }
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Start automatic target following\n\nAuto-enables all basic features");
        }
    } else {
        if (ImGui::Button("Stop Follow", ImVec2(-1, 35))) {
            Trove::stop_follow();
        }
    }

    // Display target information during follow
    if (Trove::is_follow_running()) {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "Current: %s", Trove::get_current_target_info().c_str());
        ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "Next: %s", Trove::get_next_target_info().c_str());
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Aim settings
    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "Aim Settings");
    ImGui::BeginTable("AimTable", 2, ImGuiTableFlags_SizingStretchSame);

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::Checkbox("Aim Boss", &g_aimBoss);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Aim at boss-type targets");
    }

    ImGui::TableSetColumnIndex(1);
    ImGui::Checkbox("Aim Normal", &g_aimNormal);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Aim at normal mob targets");
    }

    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    if (ImGui::SliderInt("Aim Range", &g_aimRange, 1, 120)) {
        if (Trove::is_aim_running()) {
            Trove::update_aim_settings(g_aimBoss, g_aimNormal, g_aimRange, g_aimFreq);
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Maximum aiming distance (1-120 units)");
    }

    ImGui::TableSetColumnIndex(1);
    if (ImGui::SliderInt("Aim Frequency", &g_aimFreq, 1, 100)) {
        if (Trove::is_aim_running()) {
            Trove::update_aim_settings(g_aimBoss, g_aimNormal, g_aimRange, g_aimFreq);
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Aiming update frequency (1-100)");
    }

    ImGui::EndTable();

    // Start/Stop button for aim
    if (!Trove::is_aim_running()) {
        if (ImGui::Button("Start Aim", ImVec2(-1, 35))) {
            if (isInitialized) {
                Trove::start_autoaim(g_aimBoss, g_aimNormal, g_aimRange, g_aimFreq);
            }
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Start automatic aiming\n\nAuto-enables all basic features");
        }
    } else {
        if (ImGui::Button("Stop Aim", ImVec2(-1, 35))) {
            Trove::stop_autoaim();
        }
    }

    // Display target information during aim
    if (Trove::is_aim_running()) {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "Aiming at: %s", Trove::get_current_target_info().c_str());
        ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "Next: %s", Trove::get_next_target_info().c_str());
    }

    ImGui::PopItemWidth();

    // Second column - List system
    ImGui::TableSetColumnIndex(1);
    ImGui::PushItemWidth(-1);

    // List system - special section
    ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "List System");
    ListManager::DrawListManager();

    ImGui::PopItemWidth();

    ImGui::EndTable();

    // Stop All button at bottom
    ImGui::Separator();
    if (ImGui::Button("🛑 STOP ALL FEATURES", ImVec2(-1, 40))) {
        Trove::stop_all();
        g_bypass = false;
        g_noclip = false;
        g_autoAtk = false;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Completely stop all features:\n- Follow Target\n- Auto Aim\n- Auto Attack\n- Bypass\n- NoClip");
    }

    // Compact bottom bar
    ImGui::Separator();
    ImGui::BeginTable("Footer", 2, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();

    ImGui::TableSetColumnIndex(0);
    if (isInitialized) {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "✅ Game connected");
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "❌ Game not found");
    }

    ImGui::TableSetColumnIndex(1);
    ImGui::Text("Scale-based detection: More accurate targeting");

    ImGui::EndTable();

    // Global hotkeys (evaluated every frame)
    update_hotkeys(isInitialized);

    ImGui::End();
}
