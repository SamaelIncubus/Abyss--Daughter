// Include guard for this header.
#pragma once
#include <SFML/Window/Keyboard.hpp>
// std::array stores a compile-time fixed number of binding values.
#include <array>
#include <filesystem>
#include <string>

/**
 * Defines settings, actions and progress data
 */

// Gameplay action indices; independent of physical keyboard or mouse codes.
enum Action
{
    Left,
    Right,
    Jump,
    Sprint,
    Switch,
    Anchor,
    Interact,
    Attack,
    Block,
    Grapple,
    Recall,
    // Sentinel: total number of actions (11), not a playable action.
    ActionCount
};
// Declaration of the display-name array defined once in Settings.cpp.
extern const std::array<const char *, ActionCount> ActionNames;


// User preferences persist independently from game progression.
struct Settings
{
    int resolution = 0; // 1280x720, 1600x900, 1920x1080
    int mode = 0;       // windowed, borderless, fullscreen
    // keys stores keyboard and mouse bindings
    std::array<int, ActionCount> keys{}; 
    // Constructor supplies defaults if no valid settings file exists.
    Settings();
    // Validate a settings file; return false without changing the object on failure.
    bool load(const std::filesystem::path &file);
    // Write current values to disk without modifying this Settings object.
    bool save(const std::filesystem::path &file) const;
};

// Stores the minimum data required to reconstruct a room-start checkpoint.
struct Progress
{
    // Zero-based room index.
    int room = 0;
    // Bitmask of abilities earned in all earlier rooms.
    int abilities = 0;
    // Validate the saved checkpoint before replacing the current data.
    bool load(const std::filesystem::path &file);
    // Write the room-start checkpoint to the specified file.
    bool save(const std::filesystem::path &file) const;
};

// Resolve an application-data directory appropriate to the current platform.
std::filesystem::path dataFolder();
// Convert a stored binding code to readable text for the HUD and settings.
std::string keyName(int key);
