// AutoFarm/trove_control.cpp
#include "trove_control.h"
#include "targets.h"
#include "list_manager.h"
#include <windows.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <thread>
#include <chrono>

#include "AutoFarm/libs/Module.hpp"
#include "AutoFarm/libs/Game.hpp"

namespace {
    Memory::DWORD g_pid = 0;
    bool g_initialized = false;
    bool g_manualPidSelected = false;

    // -----------------------------------------------------------------
    // 1. Pattern joining function
    // -----------------------------------------------------------------
    static std::string join(const std::vector<std::string>& v){
        std::string s; s.reserve(v.size()*12);
        for(const auto& x:v){ s+=x; s+=','; }
        return s;
    }

    // -----------------------------------------------------------------
    // 2. Get target list (Whitelist) - modified to support new classification system
    // -----------------------------------------------------------------
    static std::string getTargetStr(bool useWhitelist, const std::vector<std::string>& fallback)
    {
        if (ListManager::IsListSystemEnabled() && useWhitelist) {
            std::string out;
            const auto wl = ListManager::GetEffectiveWhitelist();

            for (const auto& e : wl) {
                out += e.pattern + ",";
            }
            return out;
        }

        // fallback → default list
        return join(fallback);
    }

    // -----------------------------------------------------------------
    // 3. Get Blacklist
    // -----------------------------------------------------------------
    static std::string getNoTargetStr(bool useBlacklist, const std::vector<std::string>& fallback)
    {
        if (ListManager::IsListSystemEnabled() && useBlacklist) {
            std::string out;
            const auto bl = ListManager::GetEffectiveBlacklist();
            for (const auto& e : bl) {
                out += e.pattern + ",";
            }
            return out;
        }

        // fallback → old list
        return join(fallback);
    }

    // -----------------------------------------------------------------
    // State variables
    // -----------------------------------------------------------------
    static bool g_followRunning = false;
    static bool g_aimRunning    = false;
    static bool g_autoAttackEnabled = false;
    static std::string g_autoAttackSettings = "300|1000";
    
    // Target information
    static std::string g_currentTargetInfo = "No target";
    static std::string g_nextTargetInfo = "No next target";
    
    // Previous feature states (for auto-restart)
    static bool g_lastBypassState = true;
    static bool g_lastNoclipState = true;
    static bool g_lastAutoAttackState = true;
    static std::string g_lastAutoAttackSettings = "300|1000";
    
    // Helper function to check if thread is actually running
    static bool is_thread_running(Memory::DWORD pid, const std::string& functionName) {
        return Module::functionRunMap[{pid, functionName}].load();
    }
}

namespace Trove {

std::vector<ProcessEntry> list_processes() {
    std::vector<ProcessEntry> out;

    const auto pids = Memory::GetProcessPid("Trove.exe");
    out.reserve(pids.size());

    for (const auto& pid : pids) {
        ProcessEntry e{};
        e.pid = static_cast<uint32_t>(pid);
        e.playerName = "Unknown";

        // Try to read in-game player name from Player::Data::nameOffsets.
        // This is best-effort: if offsets/signature are outdated, we'll keep "Unknown".
        Game game(static_cast<Memory::DWORD>(pid));
        game.UpdateAddress(static_cast<Memory::DWORD>(pid));

        // Resolve player object first, then the name string.
        auto& player = game.data.player;
        player.UpdateBaseAddress(game.baseAddress).UpdateAddress();

        auto nameObj = player.data.name;
        nameObj.UpdateBaseAddress(player.address).UpdateAddress();
        if (nameObj.address != 0) {
            nameObj.UpdateData(32);
            if (!nameObj.data.empty()) {
                e.playerName = nameObj.data;
            }
        }

        out.emplace_back(std::move(e));
    }

    return out;
}

bool select_process(uint32_t pid) {
    if (pid == 0) return false;

    // If we're switching processes, stop all features on the current one first.
    if (g_initialized && g_pid != 0 && g_pid != pid) {
        stop_all();
    }

    g_manualPidSelected = true;
    return init_pid("Trove.exe", pid);
}

uint32_t current_pid() {
    return static_cast<uint32_t>(g_pid);
}

bool init_pid(const char* processName, unsigned long overridePid){
    if (overridePid) { 
        g_pid = overridePid; 
        g_initialized = true;
        g_manualPidSelected = true;
        return true; 
    }

    // If user manually selected a PID before, do not auto-swap to another one.
    if (g_manualPidSelected && g_pid != 0) {
        return g_initialized;
    }
    
    // Multiple attempts to find process
    for (int i = 0; i < 5; i++) {
        auto pids = Memory::GetProcessPid(processName);
        if (!pids.empty()) {
            g_pid = pids[0];
            g_initialized = true;
            return true;
        }
        
        // Wait a bit before retrying
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    
    g_pid = 0;
    g_initialized = false;
    return false;
}

bool is_initialized() {
    return g_initialized && g_pid != 0;
}

bool is_game_running() {
    return is_initialized();
}

bool check_and_initialize() {
    if (is_initialized()) return true;
    return init_pid("Trove.exe");
}

/* ---------- BASIC ---------- */
void set_bypass(bool on){ 
    if (!check_and_initialize()) return;
    g_lastBypassState = on;
    FunctionOn(g_pid,"SetByPass", on?"1":"0", false); 
}

void set_noclip(bool on){ 
    if (!check_and_initialize()) return;
    g_lastNoclipState = on;
    FunctionOn(g_pid,"SetNoClip", on?"1":"0", false); 
}

void set_autoattack(bool on, const std::string& s){
    if (!check_and_initialize()) return;
    
    if (!on && g_autoAttackEnabled) {
        // Multiple attempts to stop thread
        for (int i = 0; i < 3; i++) {
            FunctionOff(g_pid, "SetAutoAttack");
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            
            // Verify thread stopped
            if (!is_thread_running(g_pid, "SetAutoAttack")) {
                break;
            }
        }
        g_autoAttackEnabled = false;
        return;
    }
    
    if (on) {
        g_autoAttackEnabled = true;
        g_autoAttackSettings = s;
        g_lastAutoAttackState = true;
        g_lastAutoAttackSettings = s;
        FunctionOn(g_pid,"SetAutoAttack", s.c_str(), false);
    }
}

/* ---------- FOLLOW ---------- */
void start_follow(bool boss, bool mapScan, unsigned spd, unsigned frq){
    if (!check_and_initialize()) return;
    
    char buf[1024];
    
    const std::string targetStr   = getTargetStr(ListManager::IsUsingWhitelist(), targetFollow);
    const std::string noTargetStr = getNoTargetStr(ListManager::IsUsingBlacklist(), noTargetFollow);
    
    // Use new classification system
    int bossFlag = (ListManager::IsListSystemEnabled() && ListManager::IsUsingWhitelist()) ? 0 : (boss ? 1 : 0);

    std::snprintf(buf,sizeof(buf), "%s|%s|%s|%d|%d|%u|%u",
                  " ", targetStr.c_str(), noTargetStr.c_str(),
                  bossFlag, mapScan?1:0, spd, frq);
    
    // Automatically enable all basic features when starting follow
    if (g_lastBypassState) set_bypass(true);
    if (g_lastNoclipState) set_noclip(true);
    if (g_lastAutoAttackState) set_autoattack(true, g_lastAutoAttackSettings);
    
    FunctionOn(g_pid,"FollowTarget", buf, false);
    g_followRunning = true;
    
    // Update target information
    g_currentTargetInfo = "🔍 Searching for target...";
    g_nextTargetInfo = "📡 Scanning area...";
}

void stop_follow(){ 
    // Check if system is initialized
    if (!is_initialized()) return;
    
    // Stop follow thread
    FunctionOff(g_pid,"FollowTarget"); 
    
    // Wait a bit for thread to stop
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    // Ensure thread stops
    for (int i = 0; i < 3; i++) {
        if (!is_thread_running(g_pid, "FollowTarget")) {
            break;
        }
        FunctionOff(g_pid, "FollowTarget");
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    
    // Stop auto attack
    set_autoattack(false, "0|0");
    
    // Stop bypass
    set_bypass(false);
    
    // Stop noclip
    set_noclip(false);
    
    // Update states
    g_followRunning = false;
    g_lastBypassState = false;
    g_lastNoclipState = false;
    g_lastAutoAttackState = false;
    
    // Update display
    g_currentTargetInfo = "🛑 Follow stopped";
    g_nextTargetInfo = "🛑 All features disabled";
}

void update_follow_settings(bool boss, bool mapScan, unsigned spd, unsigned frq){
    if (g_followRunning) {
        // Stop and restart with new settings for proper update
        stop_follow();
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Small delay
        start_follow(boss, mapScan, spd, frq);
    }
}

/* ---------- AUTOAIM ---------- */
void start_autoaim(bool boss,bool normal,unsigned range,unsigned freq){
    if (!check_and_initialize()) return;
    
    char buf[1024];
    
    // FIX: Auto Aim should use list system when enabled
    // Get lists based on list system settings
    const std::string targetStr   = getTargetStr(ListManager::IsUsingWhitelist(), targetAutoAim);
    const std::string noTargetStr = getNoTargetStr(ListManager::IsUsingBlacklist(), noTargetAutoAim);
    
    // Use new classification system
    int aimBossFlag   = (ListManager::IsListSystemEnabled() && ListManager::IsUsingWhitelist()) ? 0 : (boss   ? 1 : 0);
    int aimPlantFlag  = 0;
    int aimNormalFlag = (ListManager::IsListSystemEnabled() && ListManager::IsUsingWhitelist()) ? 0 : (normal ? 1 : 0);

    std::snprintf(buf,sizeof(buf), "%d|%d|%d|%s|%s|%u|%u",
                  aimBossFlag, aimPlantFlag, aimNormalFlag,
                  targetStr.c_str(), noTargetStr.c_str(),
                  range, freq);
    
    FunctionOn(g_pid,"AutoAim", buf, false);
    g_aimRunning = true;
    
    // Update target information
    g_currentTargetInfo = "🎯 Aiming at target...";
    g_nextTargetInfo = "🔭 Next target in range...";
}

void stop_autoaim(){ 
    if (!is_initialized()) return;
    FunctionOff(g_pid,"AutoAim"); 
    
    // Wait a bit and ensure thread stops
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    // Multiple checks to ensure thread stops
    for (int i = 0; i < 3; i++) {
        if (!is_thread_running(g_pid, "AutoAim")) {
            break;
        }
        FunctionOff(g_pid, "AutoAim");
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    
    g_aimRunning = false;
    g_currentTargetInfo = "🛑 No target";
    g_nextTargetInfo = "🛑 No next target";
}

void update_aim_settings(bool boss, bool normal, unsigned range, unsigned freq){
    if (g_aimRunning) {
        // Stop and restart with new settings for proper update
        stop_autoaim();
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Small delay
        start_autoaim(boss, normal, range, freq);
    }
}

/* ---------- STOP ALL ---------- */
void stop_all(){
    // Stop all threads first
    FunctionOff(g_pid, "SetAutoAttack");
    FunctionOff(g_pid, "FollowTarget");
    FunctionOff(g_pid, "AutoAim");
    
    // Add delay to ensure all threads stop
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Check if all threads actually stopped
    g_followRunning = is_thread_running(g_pid, "FollowTarget");
    g_aimRunning = is_thread_running(g_pid, "AutoAim");
    
    // If still running, try to stop them again
    if (g_followRunning) {
        FunctionOff(g_pid, "FollowTarget");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        g_followRunning = is_thread_running(g_pid, "FollowTarget");
    }
    
    if (g_aimRunning) {
        FunctionOff(g_pid, "AutoAim");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        g_aimRunning = is_thread_running(g_pid, "AutoAim");
    }
    
    // Then stop features
    set_autoattack(false, "0|0");
    set_bypass(false);
    set_noclip(false);
    
    // Update previous states
    g_lastBypassState = false;
    g_lastNoclipState = false;
    g_lastAutoAttackState = false;
    
    g_currentTargetInfo = "🛑 All features stopped";
    g_nextTargetInfo = "🛑 No target";
    
    // Reset follow and aim running states
    g_followRunning = false;
    g_aimRunning = false;
}

/* ---------- STATE CHECK ---------- */
bool is_follow_running() { 
    if (!g_initialized) return false;
    return g_followRunning && is_thread_running(g_pid, "FollowTarget"); 
}

bool is_aim_running() { 
    if (!g_initialized) return false;
    return g_aimRunning && is_thread_running(g_pid, "AutoAim"); 
}

/* ---------- LIST MANAGEMENT ---------- */
std::vector<TargetEntry> get_whitelist_entries() { return Whitelist; }
std::vector<TargetEntry> get_blacklist_entries() { return Blacklist; }

void update_whitelist_entries(const std::vector<TargetEntry>& entries) { Whitelist = entries; }
void update_blacklist_entries(const std::vector<TargetEntry>& entries) { Blacklist = entries; }

/* ---------- New classification system ---------- */
BossDetectionMode get_boss_detection_mode() {
    return g_bossDetectionMode;
}

void set_boss_detection_mode(BossDetectionMode mode) {
    g_bossDetectionMode = mode;
}

std::string get_current_target_info() {
    return g_currentTargetInfo;
}

std::string get_next_target_info() {
    return g_nextTargetInfo;
}

// Function to update target information with detailed info
void update_target_info(const std::string& current, const std::string& next) {
    g_currentTargetInfo = current;
    g_nextTargetInfo = next;
}

// Helper function to update target information with detailed data
void update_detailed_target_info(const std::string& name, uint32_t level, float scale, 
                                float distance, double health, bool isBoss) {
    std::stringstream ss;
    ss << "🎯 " << name;
    ss << " | Lv: " << level;
    ss << " | Scale: " << std::fixed << std::setprecision(2) << scale;
    ss << " | Dist: " << std::fixed << std::setprecision(1) << distance;
    ss << " | HP: " << std::fixed << std::setprecision(0) << health;
    ss << " | " << (isBoss ? "👑 BOSS" : "💀 MOB");
    
    g_currentTargetInfo = ss.str();
}

// Helper function to update next target information
void update_detailed_next_target_info(const std::string& name, uint32_t level, float scale,
                                     float distance, bool isBoss) {
    if (name.empty() || name == "No target") {
        g_nextTargetInfo = "🔄 No next target";
        return;
    }
    
    std::stringstream ss;
    ss << "⏭️ " << name;
    ss << " | Lv: " << level;
    ss << " | Scale: " << std::fixed << std::setprecision(2) << scale;
    ss << " | Dist: " << std::fixed << std::setprecision(1) << distance;
    ss << " | " << (isBoss ? "👑 BOSS" : "💀 MOB");
    
    g_nextTargetInfo = ss.str();
}

// Get basic feature states (for display in UI)
bool get_last_bypass_state() { return g_lastBypassState; }
bool get_last_noclip_state() { return g_lastNoclipState; }
bool get_last_autoattack_state() { return g_lastAutoAttackState; }
std::string get_last_autoattack_settings() { return g_lastAutoAttackSettings; }
}
