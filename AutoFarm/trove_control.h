// AutoFarm/trove_control.h
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "targets.h"

namespace Trove {
bool init_pid(const char* processName="Trove.exe", unsigned long overridePid=0);

// -----------------------------------------------------------------------------
// Process selection (multi-client support)
// -----------------------------------------------------------------------------
struct ProcessEntry {
    uint32_t pid;
    std::string playerName;
};

// Return all running Trove.exe processes with their PID and in-game player name.
std::vector<ProcessEntry> list_processes();

// Select a specific Trove process to attach to.
// Returns false if PID is 0 or process cannot be opened.
bool select_process(uint32_t pid);

// Currently attached PID (0 if not attached).
uint32_t current_pid();

// Basics
void set_bypass(bool on);
void set_noclip(bool on);
void set_autoattack(bool on, const std::string& intervalMinMax="300|1000");

// Following
void start_follow(bool boss, bool mapScan, unsigned speed, unsigned freq);
void stop_follow();
void update_follow_settings(bool boss, bool mapScan, unsigned speed, unsigned freq);

// Aiming
void start_autoaim(bool boss, bool normal, unsigned range, unsigned freq);
void stop_autoaim();
void update_aim_settings(bool boss, bool normal, unsigned range, unsigned freq);

// All
void stop_all();

// State checking functions
bool is_follow_running();
bool is_aim_running();
bool is_game_running();

// Advanced list management
std::vector<TargetEntry> get_whitelist_entries();
std::vector<TargetEntry> get_blacklist_entries();
void update_whitelist_entries(const std::vector<TargetEntry>& entries);
void update_blacklist_entries(const std::vector<TargetEntry>& entries);

// New classification system
BossDetectionMode get_boss_detection_mode();
void set_boss_detection_mode(BossDetectionMode mode);
std::string get_current_target_info();
std::string get_next_target_info();
void update_target_info(const std::string& current, const std::string& next);

// New functions for detailed information
void update_detailed_target_info(const std::string& name, uint32_t level, float scale, 
                                float distance, double health, bool isBoss);
void update_detailed_next_target_info(const std::string& name, uint32_t level, float scale,
                                     float distance, bool isBoss);

// Functions to get feature states
bool get_last_bypass_state();
bool get_last_noclip_state();
bool get_last_autoattack_state();
std::string get_last_autoattack_settings();

// New functions for initialization checking
bool is_initialized();
bool check_and_initialize();
}
