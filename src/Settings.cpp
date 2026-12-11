#include "Settings.hpp"
// Environment variables for the user-data folder.
#include <cstdlib>
// File streams for text-based serialisation and deserialisation.
#include <fstream>
#include <algorithm>
// Non-throwing filesystem error reporting for directory creation.
#include <system_error>

/**
 * Saves and loads data from disk
 */

// Display names must remain in exactly the same order as the Action enum.
const std::array<const char *, ActionCount> ActionNames = {
    "Move left", 
    "Move right", 
    "Jump / hover", 
    "Sprint", 
    "Summon / switch", 
    "Anchor / crouch", 
    "Interact", 
    "Sword attack", 
    "Shield block", 
    "Grapple", 
    "Recall Shasa"
};

// Default keyboard and mouse bindings (controller support has been removed).
// Constructor of the Settings structure
Settings::Settings()
{
    // Creates a type alias
    using K = sf::Keyboard;
    // Each position corresponds to one action; 1001 = right mouse, 1000 = left mouse.
    keys = {K::A, K::D, K::Space, K::LShift, K::E, K::S, K::W, 1001, 1000, K::F, K::Q};
}

// Private helper: ensure the parent directory exists; this does not guarantee the file is writable.
static bool writable(const std::filesystem::path &file)
{
    // Use an error_code instead of throwing on directory-creation failure.
    std::error_code ec;
    if (!file.parent_path().empty())
        std::filesystem::create_directories(file.parent_path(), ec);
    // Return true when no directory creation error was reported.
    return !ec;
}

// Serialize resolution, window mode and keyboard/mouse bindings into settings.txt.
bool Settings::save(
    const std::filesystem::path& file
) const {
    // Do not open the output file if preparing its directory failed.
    if (!writable(file))
        return false;

    // Open in output mode, replacing previous file contents.
    std::ofstream out(file);

    // Version identifier followed by two validated numeric display indices.
    out << "ABYSS_SETTINGS_1\n"
        << resolution << ' '
        << mode << '\n';

    // Write one integer per action, separated by whitespace.
    for (int k : keys)
        out << k << ' ';

    out << '\n';

    // Close explicitly so stream failure during closing can be reflected in the result.
    out.close();

    // Stream conversion to bool reports whether the output succeeded.
    return bool(out);
}

// Deserialize into a temporary object; reject invalid files without partially changing preferences.
bool Settings::load(
    const std::filesystem::path& file
) {
    // Construct defaults before reading; this is separate from the current Settings object.
    Settings next;
    std::ifstream in(file);
    std::string version;

    // Extraction must succeed; also validate the expected identifier and display indices.
    if (!(in >> version
        >> next.resolution
        >> next.mode)
        || version != "ABYSS_SETTINGS_1"
        || next.resolution < 0
        || next.resolution > 2
        || next.mode < 0
        || next.mode > 2)
        return false;

    // Reference each array element so extraction updates the temporary object itself.
    for (int& k : next.keys) {
        if (!(in >> k) ||
            // Accept SFML keyboard identifiers (except reserved Escape) or the two custom mouse IDs.
            !((k >= 0 &&
                k < sf::Keyboard::KeyCount &&
                k != sf::Keyboard::Escape)
                || k == 1000
                || k == 1001))
            return false;
    }

    // this is a pointer to the current object; dereference it to copy in validated data.
    *this = next;

    return true;
}

// Saving progression to disk
// The save file is a simple text file
// Store only the room and previously earned abilities; no exact position, health or enemy state.
bool Progress::save(const std::filesystem::path &file) const
{
    // Create the parent directory before trying to open the file.
    if (!writable(file))
        return false;
    std::ofstream out(file);
    // ABYSS_SAVE_1	Save file format identifier
    // Zero-based checkpoint room index.
    // Ability bitmask expected at the start of that room.
    out << "ABYSS_SAVE_1\n"
        << room << ' ' << abilities << '\n';
    // Check the stream state after closing.
    out.close();
    return bool(out);
}

// Validate loaded data
// Read a checkpoint and validate both numeric ranges and progression consistency.
bool Progress::load(const std::filesystem::path &file)
{
    std::ifstream in(file);
    std::string version;
    // Read into a temporary checkpoint so a failed load leaves the original untouched.
    Progress next;
    // Accept room indices 0-4 and ability masks 0-15 only.
    if (!(in >> version >> next.room >> next.abilities) || version != "ABYSS_SAVE_1" || next.room < 0 || next.room > 4 || next.abilities < 0 || next.abilities > 15)
        return false;
    // A room checkpoint must include all abilities earned in earlier rooms.
    // Example: room 3 requires (1 << 3) - 1 = 7 (Shield, Sword and Wings).
    if (next.abilities != ((1 << next.room) - 1))
        return false;
    // Prevent invalid files from partially overwriting valid progression data
    *this = next;
    return true;
}

// Resolve the local data folder; do not depend on the installation directory being writable.
std::filesystem::path dataFolder()
{
// Conditional compilation chooses the Windows-specific path when targeting Windows.
#ifdef _WIN32
    // Wide-character environment variable supports Windows user paths.
    if (const wchar_t *p = _wgetenv(L"LOCALAPPDATA"))
        return std::filesystem::path(p) / "AbyssDaughter";
#else
    // Prefer the standard XDG data directory on non-Windows builds.
    if (const char *p = std::getenv("XDG_DATA_HOME"))
        return std::filesystem::path(p) / "AbyssDaughter";
    // Otherwise use a conventional per-user data location under HOME.
    if (const char *p = std::getenv("HOME"))
        return std::filesystem::path(p) / ".local/share/AbyssDaughter";
#endif
    // Fallback: use a userdata folder relative to the current working directory.
    return std::filesystem::current_path() / "userdata";
}

// Convert the numeric binding ID into a readable UI label.
std::string keyName(int k)
{
    using K = sf::Keyboard;
    // SFML letter enum values are sequential; calculate a character relative to A.
    if (k >= K::A && k <= K::Z)
        return std::string(1, char('A' + k - K::A));
    // Use the same approach for top-row digits.
    if (k >= K::Num0 && k <= K::Num9)
        return std::string(1, char('0' + k - K::Num0));
    // Handle common special keys and the two custom mouse codes.
    switch (k)
    {
    case K::Space:
        return "Space";
    case K::LShift:
        return "L Shift";
    case K::RShift:
        return "R Shift";
    case K::LControl:
        return "L Ctrl";
    case K::RControl:
        return "R Ctrl";
    case K::Left:
        return "Left";
    case K::Right:
        return "Right";
    case K::Up:
        return "Up";
    case K::Down:
        return "Down";
    case K::Enter:
        return "Enter";
    case K::Tab:
        return "Tab";
    case K::Backspace:
        return "Backspace";
    case 1000:
        return "Mouse L";
    case 1001:
        return "Mouse R";
    // Fallback label for other valid key identifiers.
    default:
        return "Key " + std::to_string(k);
    }
}
