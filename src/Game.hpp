// Header guard: include this declaration at most once per translation unit.
#pragma once
// SFML graphics types for the window, font, view, colours and rectangles.
#include <SFML/Graphics.hpp>
// Own the physics wrapper and settings/progress structures by composition.
#include "Physics.hpp"
#include "Settings.hpp"
// Fixed-size arrays, dynamic collections and text strings from the standard library.
#include <array>
#include <vector>
#include <string>


/** 
 * Central application controller: owns the window, physics wrapper, persistent data and gameplay state.
 */
class Game
{
public:
    // Public entry point; returns an exit code to main().
    int run();

// Implementation details are private to the Game class.
private:
    // Application states; update and draw behaviour depend on the current state.
    enum class State
    {
        Menu,
        Playing,
        Pause,
        Options,
        Won
    };
    // Represent Key Items, Unlocking abilities with bitmasks
	// Shield = 1 (0001), Sword = 2 (0010), Wings = 4 (0100), Hook = 8 (1000)
    enum Item
    {
        Shield = 1,
        Sword = 2,
        Wings = 4,
        Hook = 8
    };
	// Represent Enemy types
    enum class EnemyKind
    {
        Mage,
        Canine,
        Knight,
        Angel
    };
	// Represent Enemy behaviour
    enum class Behaviour
    {
        // Move around the original position
        Patrol,
        // Move towards Lyudy
        Chase,
        // Attempt to damage Lyudy
        Attack,
        // Temporarily stop normal behaviour
        Hurt,
        // No longer participate in enemy updates or rendering
        Defeated
    };

	// Represents a platform in the game world 
    // A struct is a class type whose members are public by default.
    struct Platform
    {
        // Top-left position and full dimensions in world metres, converted to pixels for rendering.
        sf::FloatRect rect;
        // Box2D physical body ID
        b2BodyId body;
        // Whether the platform is barred terrain
        bool bars, 
            // Whether the platform is currently enabled
            active;
    };

    // Enemy data: positions are integrated manually, not stored in Box2D bodies.
    struct Enemy
    {
        // Type of Enemy (Mage, Canine, Knight, Angel)
        EnemyKind kind;
        // Behaviour (Patrol, Chase, Attack, Hurt, Defeated)
        Behaviour state;
        // World position in metres.
        float x, y,
            // Initial horizontal position
            origin,
            // Time remaining before another attack
            cooldown, 
            // Remaining recovery time after being hit
            hurt;
        // Remaining health
        int hp; 
        // Whether the enemy has an active shield
        bool shield; 
    };

    // Enemy Projectile 
    struct Bolt
    {
        // Position in metres and horizontal velocity in metres per second.
        float x, y, vx;
    };

    // Window owns the rendering context and receives SFML events.
    sf::RenderWindow window;
    // Font stays alive for every temporary sf::Text that refers to it.
    sf::Font font;
    // View maps the fixed logical coordinate system to the actual window.
    sf::View view;
    // Owns the Box2D world; reset when a new room is constructed.
    Physics physics;
    // Current keyboard/mouse bindings and display preferences.
    Settings settings;
    // Room-start checkpoint; not a snapshot of the entire world.
    Progress checkpoint;
    // User-specific data directory, resolved at construction.
    std::filesystem::path folder = dataFolder();
    // state is the current screen; optionsReturn remembers the screen that opened Settings.
    State state = State::Menu, optionsReturn = State::Menu;

    // Menu selection, settings row selection and current binding capture.
    // Index of the highlighted option in the main, pause or victory menu.
    int selected = 0, 
        // Identifies the selected settings row
        optionRow = 0,
        // Identifies the action currently being remapped
        // -1 means no action is being remapped.
        capture = -1;

    // Whether the SFML window currently has keyboard/mouse focus.
    bool focused = true,
        // True if the checkpoint was successfully loaded or saved.
        saveExists = false,
        // True when an input event completes or cancels a binding capture this frame.
        bindingEvent = false;
    
    // Arrays store information about the input behaviour
    std::array<bool, ActionCount> 
        // Is the action currently active?
        held{}, 
        // Should the current simulation step process a new press?
        pressed{}, 
        // Has a new press been detected but not yet consumed?
        pending{},
        // Was the action active during the previous sample?
        previous{};

    // Previous states of six fixed menu actions, used for rising-edge detection.
    std::array<bool, 6> menuPrev{};

    // std::vector is a dynamically sized collection of objects
    // Platforms store both rendering geometry and physics handles.
    std::vector<Platform> platforms;
    // Enemies store manually updated gameplay state; defeated entries remain until room reset.
    std::vector<Enemy> enemies;
    // Active projectiles; expired ones are removed in updateEnemies().
    std::vector<Bolt> bolts;

    // 	ID of Lyudy's and Shasa's physics body
    // Null IDs until startRoom creates the bodies.
    b2BodyId lyudy = b2_nullBodyId, shasa = b2_nullBodyId;

    // scene index
    // Zero-based room index: 0 to 4.
    int room = 0, 
        // Bitmask containing unlocked abilities
        abilities = 0, 
        // Lyudy's health points
        hp = 4, 
        // Index of the gate in platforms; -1 means no registered gate.
        gate = -1;

    // Whether Shasa is present in the world
    bool summoned = false,
        // Whether the player is controlling Shasa
        shadow = false, 
        // Whether Shasa is in anchor form
        anchored = false, 
        // Whether the gate has been opened
        unlocked = false, 
        // Whether the current objective is complete (pickup collected, or both final enemies defeated).
        collected = false;

	//  Whether the double jump has been used
    bool doubleUsed = false, 
        // Latched successful projectile block, used to unlock the Mage gate.
        blocked = false;

    // Direction the player last moved (1 for right, -1 for left)
    int facing = 1;

    // Remaining duration of the sword attack visual effect, in seconds.
    float attackTimer = 0, 
		// Remaining cooldown time before the next attack can be performed
        attackCooldown = 0,
		// Remaining duration of invulnerability after taking damage
        invulnerability = 0, 
        //Remaining duration of active grapple
        hookTimer = 0;


    // Remaining message lifetime and accumulated simulated gameplay time, both in seconds.
    float messageTime = 0, elapsed = 0;
    // Text of the current temporary status message.
    std::string message;
    // --- Window and resource management ---
    // Load a system font, returning whether a candidate succeeded.
    bool loadFont();
    // Create the SFML window from the selected display settings.
    void createWindow();
    // Preserve the logical aspect ratio when applying a viewport.
    void resizeView();
    // --- Input and menu control ---
    // Handle queued SFML window events and capture remapped inputs.
    void pollEvents();
    // Sample physical keyboard/mouse input and buffer new presses.
    void sampleInput();
    // Interpret fixed navigation controls and manage menu state transitions.
    void menuInput();
    // Execute the highlighted menu option.
    void selectMenu();
    // Assign a new binding, swap conflicts, save preferences.
    void applyBinding(int code);
    // --- Level construction and persistence ---
    // Reset to the first room with no acquired abilities.
    void startNew();
    // Rebuild the physics world, geometry, enemies and room state from checkpoint data.
    void startRoom(int index, int items);
    // Create a platform at a top-left world position; bars have a different collision category.
    void addPlatform(float x, float y, float w, float h, bool bars = false);
    // Append enemy data at the given position, optionally with a shield.
    void addEnemy(EnemyKind kind, float x, float y, int health, bool shield = false);
    // Disable the gate in physics and rendering, and latch the unlocked flag.
    void openGate();
    // Write the room-start checkpoint and report success.
    bool saveCheckpoint();
    // Load the next room or enter the Won state.
    void nextRoom();
    // --- Simulation ---
    // Advance player input, abilities, physics, puzzles and progression by dt seconds.
    void update(float dt);
    // Update enemy behaviours, projectiles and incoming damage.
    void updateEnemies(float dt);
    // Apply damage unless invulnerable; respawn when health reaches zero.
    void damage();
    // Set a temporary message; default duration is 2.5 seconds.
    void tell(const std::string &s, float seconds = 2.5f);
    // Return the controlled character body without modifying the Game object.
    b2BodyId activeBody() const;
    // --- Rendering ---
    // Select the appropriate screen and present a complete frame.
    void draw();
    // Draw scenery, entities, effects and the gameplay HUD.
    void drawLevel();
    // Draw main, pause or victory menu.
    void drawMenu();
    // Draw display options and keyboard/mouse binding rows.
    void drawOptions();
    // Read a physical body position and render its character.
    void drawPerson(b2BodyId body, bool isShadow, bool active);
    // Draw a filled rectangle in logical pixels.
    void rect(float x, float y, float w, float h, sf::Color color);
    // Draw a filled circle centred at x/y.
    void circle(float x, float y, float r, sf::Color color);
    // Draw a string at a logical position using the shared font.
    void label(const std::string &s, float x, float y, unsigned size, sf::Color color = sf::Color::White);
    // Draw text horizontally centred in the logical view.
    void centered(const std::string &s, float y, unsigned size, sf::Color color = sf::Color::White);
};
