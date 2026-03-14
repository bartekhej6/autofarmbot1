// AutoFarm/list_manager.cpp
#include "list_manager.h"
#include "targets.h"
#include "imgui/imgui.h"
#include <algorithm>
#include <string>
#include <cstring>
#include <vector>
#include <fstream>
#include <sstream>

// Static variable definitions
int ListManager::editingIndex = -1;
bool ListManager::isEditingWhitelist = false;
char ListManager::editBuffer[256] = "";
int ListManager::editType = 0;
bool ListManager::editEnabled = true;
int ListManager::selectedTab = 0;
char ListManager::searchFilter[128] = "";
bool ListManager::useWhitelist = false;
bool ListManager::useBlacklist = true;
bool ListManager::enableListSystem = false;

// Hotkeys (stored in the same config file as the list system)
bool ListManager::enableHotkeys = true;
std::string ListManager::followHotkeyText = "CTRL+1";
std::string ListManager::aimHotkeyText = "CTRL+2";

bool ListManager::hasUnsavedChanges = false;

void ListManager::DrawListManager() {
    static bool firstLoad = true;
    if (firstLoad) {
        LoadLists(); // Auto load on first draw
        firstLoad = false;
    }
    
    ImGui::BeginChild("ListManager", ImVec2(0, 400), true);
    
    // Quick controls
    DrawQuickActions();
    ImGui::Separator();
    
    // Tabs
    if (ImGui::BeginTabBar("ListsMasterTab", ImGuiTabBarFlags_None)) {
        
        // Whitelist tab
        if (ImGui::BeginTabItem("Whitelist")) {
            selectedTab = 0;
            DrawWhitelistTab();
            ImGui::EndTabItem();
        }
        
        // Blacklist tab
        if (ImGui::BeginTabItem("Blacklist")) {
            selectedTab = 1;
            DrawBlacklistTab();
            ImGui::EndTabItem();
        }
        
        // Statistics tab
        if (ImGui::BeginTabItem("Statistics")) {
            ImGui::Spacing();
            
            int activeWhite = 0, activeBlack = 0;
            int bossWhite = 0, mobWhite = 0, bothWhite = 0;
            int bossBlack = 0, mobBlack = 0, bothBlack = 0;
            
            for (const auto& entry : Whitelist) {
                if (entry.enabled) {
                    activeWhite++;
                    if (entry.type == "boss") bossWhite++;
                    else if (entry.type == "mob") mobWhite++;
                    else bothWhite++;
                }
            }
            
            for (const auto& entry : Blacklist) {
                if (entry.enabled) {
                    activeBlack++;
                    if (entry.type == "boss") bossBlack++;
                    else if (entry.type == "mob") mobBlack++;
                    else bothBlack++;
                }
            }
            
            ImGui::Text("Whitelist Statistics:");
            ImGui::Indent(10);
            ImGui::Text("Total Entries: %zu", Whitelist.size());
            ImGui::Text("Active: %d", activeWhite);
            ImGui::Text("Boss: %d | Mob: %d | Both: %d", bossWhite, mobWhite, bothWhite);
            ImGui::Unindent(10);
            
            ImGui::Spacing();
            ImGui::Text("Blacklist Statistics:");
            ImGui::Indent(10);
            ImGui::Text("Total Entries: %zu", Blacklist.size());
            ImGui::Text("Active: %d", activeBlack);
            ImGui::Text("Boss: %d | Mob: %d | Both: %d", bossBlack, mobBlack, bothBlack);
            ImGui::Unindent(10);
            
            ImGui::EndTabItem();
        }
        
        ImGui::EndTabBar();
    }
    
    ImGui::EndChild();
}

void ListManager::DrawQuickActions() {
    ImGui::BeginTable("QuickControls", 6, ImGuiTableFlags_SizingStretchSame); // Changed to 6 columns
    ImGui::TableNextRow();
    
    ImGui::TableSetColumnIndex(0);
    if (ImGui::Checkbox("Enable System", &enableListSystem)) {
        SetListSystemEnabled(enableListSystem);
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable/Disable the list system\nWhen disabled, uses default targeting");
    }
    
    ImGui::TableSetColumnIndex(1);
    if (ImGui::Checkbox("Use Whitelist", &useWhitelist)) {
        SetWhitelistEnabled(useWhitelist);
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable/Disable whitelist targeting\nOnly targets in whitelist will be followed/aimed");
    }
    
    ImGui::TableSetColumnIndex(2);
    if (ImGui::Checkbox("Use Blacklist", &useBlacklist)) {
        SetBlacklistEnabled(useBlacklist);
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable/Disable blacklist targeting\nTargets in blacklist will be ignored");
    }
    
    ImGui::TableSetColumnIndex(3);
    if (ImGui::Button("Update All")) {
        UpdateLists();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Apply all list changes immediately");
    }
    
    ImGui::TableSetColumnIndex(4);
    if (ImGui::Button("Save Lists")) {
        SaveLists();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Save all list changes to configuration file");
    }
    
    ImGui::TableSetColumnIndex(5);
    if (ImGui::Button("Load Lists")) {
        LoadLists();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Load lists from configuration file");
    }
    
    ImGui::EndTable();
    
    // Status messages
    if (!enableListSystem) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "⚠ List system is disabled - using default targeting");
    } else {
        if (useWhitelist && useBlacklist) {
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "✓ Using Whitelist + Blacklist (Whitelist priority)");
        } else if (useWhitelist) {
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "✓ Using Whitelist only");
        } else if (useBlacklist) {
            ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "✓ Using Blacklist only");
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "✗ No lists active - using default targeting");
        }
    }
    
    // Show save status
    if (hasUnsavedChanges) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "⚠ You have unsaved changes!");
    }
}

void ListManager::DrawWhitelistTab() {
    ImGui::Spacing();
    
    // Search and add bar
    ImGui::BeginTable("WhitelistHeader", 3, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();
    
    ImGui::TableSetColumnIndex(0);
    ImGui::Text("Search:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##SearchWhite", searchFilter, IM_ARRAYSIZE(searchFilter));
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Filter whitelist entries by pattern");
    }
    
    ImGui::TableSetColumnIndex(1);
    if (ImGui::Button("Add New")) {
        Whitelist.emplace_back("new_pattern", "both", true);
        editingIndex = (int)Whitelist.size() - 1;
        isEditingWhitelist = true;
        strcpy_s(editBuffer, "new_pattern");
        editType = 0;
        editEnabled = true;
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Add new pattern to whitelist");
    }
    
    ImGui::TableSetColumnIndex(2);
    if (ImGui::Button("Enable All")) {
        for (auto& entry : Whitelist) entry.enabled = true;
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable all whitelist entries");
    }
    ImGui::SameLine();
    if (ImGui::Button("Disable All")) {
        for (auto& entry : Whitelist) entry.enabled = false;
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Disable all whitelist entries");
    }
    
    ImGui::EndTable();
    
    ImGui::Spacing();
    
    // Items list
    ImGui::BeginChild("WhitelistItems", ImVec2(0, 300), true);
    
    bool listEmpty = true;
    for (size_t i = 0; i < Whitelist.size(); i++) {
        auto& entry = Whitelist[i];
        
        // Filter
        if (searchFilter[0] != '\0' &&
            entry.pattern.find(searchFilter) == std::string::npos) {
            continue;
        }
        
        listEmpty = false;
        DrawEntryEditor(entry, (int)i, true);
    }
    
    if (listEmpty) {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
            searchFilter[0] ? "No matching entries found" : "Whitelist is empty");
    }
    
    ImGui::EndChild();
}

void ListManager::DrawBlacklistTab() {
    ImGui::Spacing();
    
    // Search and add bar
    ImGui::BeginTable("BlacklistHeader", 3, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();
    
    ImGui::TableSetColumnIndex(0);
    ImGui::Text("Search:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##SearchBlack", searchFilter, IM_ARRAYSIZE(searchFilter));
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Filter blacklist entries by pattern");
    }
    
    ImGui::TableSetColumnIndex(1);
    if (ImGui::Button("Add New")) {
        Blacklist.emplace_back("new_pattern", "both", true);
        editingIndex = (int)Blacklist.size() - 1;
        isEditingWhitelist = false;
        strcpy_s(editBuffer, "new_pattern");
        editType = 0;
        editEnabled = true;
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Add new pattern to blacklist");
    }
    
    ImGui::TableSetColumnIndex(2);
    if (ImGui::Button("Enable All")) {
        for (auto& entry : Blacklist) entry.enabled = true;
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable all blacklist entries");
    }
    ImGui::SameLine();
    if (ImGui::Button("Disable All")) {
        for (auto& entry : Blacklist) entry.enabled = false;
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Disable all blacklist entries");
    }
    
    ImGui::EndTable();
    
    ImGui::Spacing();
    
    // Items list
    ImGui::BeginChild("BlacklistItems", ImVec2(0, 300), true);
    
    bool listEmpty = true;
    for (size_t i = 0; i < Blacklist.size(); i++) {
        auto& entry = Blacklist[i];
        
        // Filter
        if (searchFilter[0] != '\0' &&
            entry.pattern.find(searchFilter) == std::string::npos) {
            continue;
        }
        
        listEmpty = false;
        DrawEntryEditor(entry, (int)i, false);
    }
    
    if (listEmpty) {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f),
            searchFilter[0] ? "No matching entries found" : "Blacklist is empty");
    }
    
    ImGui::EndChild();
}

void ListManager::DrawEntryEditor(TargetEntry& entry, int index, bool isWhitelist) {
    ImGui::PushID(index + (isWhitelist ? 0 : 10000));
    
    bool isEditing = (editingIndex == index && isEditingWhitelist == isWhitelist);
    
    ImGui::BeginTable("EntryTable", 5, ImGuiTableFlags_SizingStretchSame);
    ImGui::TableNextRow();
    
    // Column 1: Enabled
    ImGui::TableSetColumnIndex(0);
    if (isEditing) {
        ImGui::Checkbox("##EditEnabled", &editEnabled);
    } else {
        bool oldEnabled = entry.enabled;
        ImGui::Checkbox("##Enabled", &entry.enabled);
        if (entry.enabled != oldEnabled) {
            hasUnsavedChanges = true;
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Enable/Disable this entry");
    }
    
    // Column 2: Pattern
    ImGui::TableSetColumnIndex(1);
    if (isEditing) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##EditPattern", editBuffer, IM_ARRAYSIZE(editBuffer));
    } else {
        if (entry.enabled) {
            ImGui::Text("%s", entry.pattern.c_str());
        } else {
            ImGui::TextDisabled("%s", entry.pattern.c_str());
        }
    }
    if (ImGui::IsItemHovered() && !isEditing) {
        ImGui::SetTooltip("Target pattern (regex supported)");
    }
    
    // Column 3: Type
    ImGui::TableSetColumnIndex(2);
    if (isEditing) {
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##EditType", &editType, "Both\0Boss\0Mob\0");
    } else {
        const char* typeIcon = "?";
        ImVec4 typeColor(0.8f, 0.8f, 0.8f, 1.0f);
        
        if (entry.type == "boss") {
            typeIcon = "👑";
            typeColor = ImVec4(1.0f, 0.8f, 0.0f, 1.0f);
        } else if (entry.type == "mob") {
            typeIcon = "💀";
            typeColor = ImVec4(0.8f, 0.2f, 0.2f, 1.0f);
        } else {
            typeIcon = "🔹";
            typeColor = ImVec4(0.2f, 0.8f, 1.0f, 1.0f);
        }
        
        ImGui::TextColored(typeColor, "%s %s", typeIcon, entry.type.c_str());
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Target type: Boss, Mob, or Both");
    }
    
    // Column 4: Actions
    ImGui::TableSetColumnIndex(3);
    if (isEditing) {
        if (ImGui::Button("Save")) {
            std::string oldPattern = entry.pattern;
            std::string oldType = entry.type;
            bool oldEnabled = entry.enabled;
            
            entry.pattern = editBuffer;
            entry.type = (editType == 0 ? "both" : (editType == 1 ? "boss" : "mob"));
            entry.enabled = editEnabled;
            editingIndex = -1;
            
            // Check if there was an actual change
            if (oldPattern != entry.pattern || oldType != entry.type || oldEnabled != entry.enabled) {
                hasUnsavedChanges = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            editingIndex = -1;
        }
    } else {
        if (ImGui::SmallButton("Edit")) {
            editingIndex = index;
            isEditingWhitelist = isWhitelist;
            strcpy_s(editBuffer, entry.pattern.c_str());
            editType = (entry.type == "both" ? 0 : (entry.type == "boss" ? 1 : 2));
            editEnabled = entry.enabled;
        }
    }
    
    // Column 5: Delete
    ImGui::TableSetColumnIndex(4);
    if (!isEditing && ImGui::SmallButton("Delete")) {
        if (isWhitelist) {
            Whitelist.erase(Whitelist.begin() + index);
        } else {
            Blacklist.erase(Blacklist.begin() + index);
        }
        hasUnsavedChanges = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Delete this entry");
    }
    
    ImGui::EndTable();
    ImGui::PopID();
}

void ListManager::UpdateLists() {
    // Add any necessary updates here
}

void ListManager::SaveLists() {
    // Save lists to config file
    std::ofstream configFile("autofarm_config.txt");
    if (configFile.is_open()) {
        configFile << "[Whitelist]\n";
        for (const auto& entry : Whitelist) {
            configFile << entry.pattern << "|" << entry.type << "|" << (entry.enabled ? "1" : "0") << "\n";
        }
        
        configFile << "\n[Blacklist]\n";
        for (const auto& entry : Blacklist) {
            configFile << entry.pattern << "|" << entry.type << "|" << (entry.enabled ? "1" : "0") << "\n";
        }
        
        configFile << "\n[Settings]\n";
        configFile << "enableListSystem=" << (enableListSystem ? "1" : "0") << "\n";
        configFile << "useWhitelist=" << (useWhitelist ? "1" : "0") << "\n";
        configFile << "useBlacklist=" << (useBlacklist ? "1" : "0") << "\n";

        // Hotkey settings
        configFile << "enableHotkeys=" << (enableHotkeys ? "1" : "0") << "\n";
        configFile << "followHotkey=" << followHotkeyText << "\n";
        configFile << "aimHotkey=" << aimHotkeyText << "\n";
        
        configFile.close();
        
        // Reset changes state
        hasUnsavedChanges = false;
        
        // Apply changes
        UpdateLists();
    } else {
        // Could add an error notification here
    }
}

void ListManager::LoadLists() {
    std::ifstream configFile("autofarm_config.txt");
    if (!configFile.is_open()) {
        return; // No saved config
    }
    
    std::string line;
    std::string currentSection;
    Whitelist.clear();
    Blacklist.clear();
    
    while (std::getline(configFile, line)) {
        // Remove leading/trailing whitespace
        line.erase(0, line.find_first_not_of(" \t\n\r\f\v"));
        line.erase(line.find_last_not_of(" \t\n\r\f\v") + 1);
        
        if (line.empty()) continue;
        
        if (line[0] == '[') {
            currentSection = line;
            continue;
        }
        
        // Parse the line: pattern|type|enabled
        std::istringstream ss(line);
        std::string pattern, type, enabledStr;
        if (std::getline(ss, pattern, '|') &&
            std::getline(ss, type, '|') &&
            std::getline(ss, enabledStr)) {
            bool enabled = (enabledStr == "1");
            TargetEntry entry(pattern, type, enabled);
            
            if (currentSection == "[Whitelist]") {
                Whitelist.push_back(entry);
            } else if (currentSection == "[Blacklist]") {
                Blacklist.push_back(entry);
            }
        } else if (currentSection == "[Settings]") {
            // Parse settings: key=value
            size_t eqPos = line.find('=');
            if (eqPos != std::string::npos) {
                std::string key = line.substr(0, eqPos);
                std::string value = line.substr(eqPos + 1);
                
                if (key == "enableListSystem") {
                    enableListSystem = (value == "1");
                } else if (key == "useWhitelist") {
                    useWhitelist = (value == "1");
                } else if (key == "useBlacklist") {
                    useBlacklist = (value == "1");
                } else if (key == "enableHotkeys") {
                    enableHotkeys = (value == "1");
                } else if (key == "followHotkey") {
                    followHotkeyText = value;
                } else if (key == "aimHotkey") {
                    aimHotkeyText = value;
                }
            }
        }
    }
    
    configFile.close();
    hasUnsavedChanges = false;
    
    // Apply changes
    UpdateLists();
}

// Helper function definitions
std::vector<TargetEntry> ListManager::GetEffectiveWhitelist() {
    std::vector<TargetEntry> result;
    for (const auto& entry : Whitelist) {
        if (entry.enabled) result.push_back(entry);
    }
    return result;
}

std::vector<TargetEntry> ListManager::GetEffectiveBlacklist() {
    std::vector<TargetEntry> result;
    for (const auto& entry : Blacklist) {
        if (entry.enabled) result.push_back(entry);
    }
    return result;
}
