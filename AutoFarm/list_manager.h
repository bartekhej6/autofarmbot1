// AutoFarm/list_manager.h
#pragma once
#include <vector>
#include <string>
#include "targets.h"

class ListManager {
public:
    static void DrawListManager();
    static void UpdateLists();
    static void SaveLists();
    static void LoadLists(); // New load function

    // Hotkey configuration (stored in the same config file as the list system)
    static const std::string& GetFollowHotkeyText() { return followHotkeyText; }
    static const std::string& GetAimHotkeyText() { return aimHotkeyText; }
    static bool IsHotkeysEnabled() { return enableHotkeys; }
    static void SetFollowHotkeyText(const std::string& v) { followHotkeyText = v; }
    static void SetAimHotkeyText(const std::string& v) { aimHotkeyText = v; }
    static void SetHotkeysEnabled(bool v) { enableHotkeys = v; }
    
    // Helper functions for external access
    static bool IsListSystemEnabled() { return enableListSystem; }
    static bool IsUsingWhitelist() { return useWhitelist; }
    static bool IsUsingBlacklist() { return useBlacklist; }
    static void SetListSystemEnabled(bool enabled) { enableListSystem = enabled; }
    static void SetWhitelistEnabled(bool enabled) { useWhitelist = enabled; }
    static void SetBlacklistEnabled(bool enabled) { useBlacklist = enabled; }
    static std::vector<TargetEntry> GetEffectiveWhitelist();
    static std::vector<TargetEntry> GetEffectiveBlacklist();
    
private:
    static void DrawWhitelistTab();
    static void DrawBlacklistTab();
    static void DrawEntryEditor(TargetEntry& entry, int index, bool isWhitelist);
    static void DrawQuickActions();
    
    // Editor state
    static int editingIndex;
    static bool isEditingWhitelist;
    static char editBuffer[256];
    static int editType;
    static bool editEnabled;
    
    // Tab state
    static int selectedTab;
    static char searchFilter[128];
    
    // Settings
    static bool useWhitelist;
    static bool useBlacklist;
    static bool enableListSystem;

    // Hotkey settings (UI + runtime)
    static bool enableHotkeys;
    static std::string followHotkeyText;
    static std::string aimHotkeyText;
    
    // Unsaved changes state
    static bool hasUnsavedChanges;
};
