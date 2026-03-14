// AutoFarm/targets.h
#pragma once
#include <vector>
#include <string>
#include <cstdint>

// New structure to support types
struct TargetEntry {
    std::string pattern;
    std::string type;  // "boss", "mob", "both"
    bool enabled;
    
    TargetEntry(const std::string& p = "", const std::string& t = "both", bool e = true) 
        : pattern(p), type(t), enabled(e) {}
};

// Boss classification system
enum class BossDetectionMode {
    LEVEL_BASED,    // Traditional method (based on level)
    SCALE_BASED     // New method (based on scale)
};

// Global classification settings
inline BossDetectionMode g_bossDetectionMode = BossDetectionMode::SCALE_BASED;

// Helper classification functions
inline bool classify_entity_by_scale(float scale) {
    /**
     * Same logic as Python code:
     * ban_values → Mob
     * validate_values or (0.90 < scale <= 10.0) → Boss
     * otherwise → Mob
     */

    static const std::vector<float> ban_values = {1.0f, 0.98f, 2.0f, 8.0f}; // 8.0f not confirmed
    static const std::vector<float> validate_values = {0.75f};

    // If within banned values → Mob
    for (float ban_val : ban_values) {
        if (scale == ban_val)
            return false; // Mob
    }

    // If within confirmed values or within range → Boss
    for (float valid_val : validate_values) {
        if (scale == valid_val)
            return true; // Boss
    }

    if (scale > 0.90f && scale <= 10.0f)
        return true; // Boss

    // Anything else → Mob
    return false;
}


inline bool is_boss_entity(const std::string& name, uint32_t level, float scale, BossDetectionMode mode) {
    if (mode == BossDetectionMode::SCALE_BASED) {
        return classify_entity_by_scale(scale);
    } else {
        // Traditional method (LEVEL_BASED)
        return (level >= 4 || name.find("boss") != std::string::npos);
    }
}

// Basic lists
inline const std::vector<std::string> targetAutoAim = { ".*gameplay.*" };

inline const std::vector<std::string> noTargetAutoAim = {
    "radiantprism",".*quest_spawn_trigger_radiant.*",".*goodkarma.*",".*pet.*",".*portal.*",
    ".*abilities.*",".*placeable.*",".*chest_quest_rune_vault.*",".*npc/depths/fish_wanderer_.*",
    ".*services.*",".*client.*",".*floatyes.*", ".*merchant.*"
};

inline const std::vector<std::string> targetFollow = []{
    auto v = targetAutoAim; v.insert(v.end(),{".*viking_npc.*",".*quest.*trigger.*"}); return v;
}();

inline const std::vector<std::string> noTargetFollow = noTargetAutoAim;

// Lists with types
inline std::vector<TargetEntry> Whitelist = {
    {"npc/shadow_knight", "boss", true},
};

inline std::vector<TargetEntry> Blacklist = {
    {"radiantprism", "both", true},
    {".*quest_spawn_trigger_radiant.*", "both", true},
    {"goodkarma", "both", true},
    {".*pet.*", "both", true},
    {".*portal.*", "both", true},
    {".*abilities.*", "both", true},
    {".*placeable.*", "both", true},
    {"chest_quest_rune_vault", "both", true},
    {"npc/depths/fish_wanderer_02", "both", true},
    {".*services.*", "both", true},
    {".*client.*", "both", true},
    {".*floatyes.*", "both", true},
    {".*merchant.*", "both", true},
};