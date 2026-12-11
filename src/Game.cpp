// Implementation of the central Game class. SFML displays the simulation; Box2D handles terrain and character physics.
#include "Game.hpp"
#include <SFML/Window.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

/**
 * Gameplay, rendering, menus, input and AI
 */

// Anonymous namespace: constants and helper functions are private to this translation unit.
namespace
{
    // Fixed establishes a physics simulation interval of approximately 16.67 milliseconds.
    // Scale converts metres in the physics world to logical pixels (64 pixels per metre).
    constexpr float Scale = 64.f, Fixed = 1.f / 60.f;
    // Logical screen dimensions stay constant even when the window resolution changes.
    constexpr float Width = 1280.f, Height = 720.f;
    // Shared palette keeps the prison visuals and interface colours consistent.
    const sf::Color Ink(12, 18, 28), Stone(47, 58, 72), Gold(237, 196, 114), Mist(164, 190, 204), Violet(166, 119, 237), Pale(232, 238, 242);
    // Resolution index in Settings selects one of these three window sizes.
    const std::array<sf::Vector2u, 3> Resolutions = {{{1280, 720}, {1600, 900}, {1920, 1080}}};
    // Room and item names follow the zero-based progression order.
    const char *RoomNames[] = {"I   THE PRISON CELLS", "II   THE MAGE'S CORRIDOR", "III   THE CANINE WARD", "IV   THE FORGOTTEN TOWER", "V   THE HOLY TRIAL"};
    const char *ItemNames[] = {"SHIELD", "SWORD", "WINGS", "GRAPPLE"};
    
	// Calculate the Euclidean distance between a point and a target position
    float distance(b2Vec2 p, float x, float y) { return std::hypot(p.x - x, p.y - y); }
	// Check if a point is within a certain radius of a target position
    bool near(b2Vec2 p, float x, float y, float r) { return distance(p, x, y) < r; }
   
    // sign() function determines the direction in which the enemy should move
    // Negative displacement means left; zero or positive displacement means right.
    float sign(float n) { return n < 0 ? -1.f : 1.f; }

    // Handling keyboard and mouse input
    // Helper function determines whether a particular keyboard or 
    // mouse binding is currently being held
    bool key(int code)
    {
        // 1000	Left mouse button
        if (code == 1000)
            return sf::Mouse::isButtonPressed(sf::Mouse::Left);
        // 1001	Right mouse button
        if (code == 1001)
            return sf::Mouse::isButtonPressed(sf::Mouse::Right);

        // Verifies that the integer represents a valid keyboard key before passing it to SFML
        return code >= 0 && code < sf::Keyboard::KeyCount && sf::Keyboard::isKeyPressed(
            // Converts the integer into the expected type
            static_cast<sf::Keyboard::Key>(code)
        );
    }
}

// Load a font once; the Game member owns it for the lifetime of the text rendering operations.
bool Game::loadFont()
{
    // Use a system font, not an external download or working-directory dependency.
#ifdef _WIN32
    // Read the Windows directory from the environment; use the conventional location as fallback.
    const wchar_t *windir = _wgetenv(L"WINDIR");
    const auto root = windir ? std::filesystem::path(windir) : std::filesystem::path(L"C:/Windows");
    // Try Segoe UI first, then Arial; return immediately on the first successful load.
    for (const auto *name : {L"segoeui.ttf", L"arial.ttf"})
        if (font.loadFromFile((root / "Fonts" / name).string()))
            return true;
#else
    // Non-Windows fallback paths; these do not guarantee a complete cross-platform build.
    for (const auto *file : {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf"})
        if (font.loadFromFile(file))
            return true;
#endif
    // No candidate font was loaded, so run() will report failure.
    return false;
}
// Create or recreate only the rendering window; the physics world and progress remain intact.
void Game::createWindow()
{
    // Validated settings.resolution is an index into Resolutions.
    auto size = Resolutions[static_cast<std::size_t>(settings.resolution)];
    // Combine title-bar and close flags; resize is not included.
    sf::Uint32 style = sf::Style::Titlebar | sf::Style::Close;
    if (settings.mode == 1)
    {
        // Borderless mode uses the desktop dimensions instead of the selected resolution.
        size = {sf::VideoMode::getDesktopMode().width, sf::VideoMode::getDesktopMode().height};
        style = sf::Style::None;
    }
    else if (settings.mode == 2)
    {
        // Check the requested exclusive fullscreen mode before asking SFML to create it.
        if (sf::VideoMode(size.x, size.y).isValid())
            style = sf::Style::Fullscreen;
        else
        {
            // Fall back to windowed mode rather than requesting an unsupported fullscreen mode.
            settings.mode = 0;
            tell("Unsupported fullscreen resolution. Using windowed mode.");
        }
    }
    window.create(sf::VideoMode(size.x, size.y), "Abyss' Daughter", style);
    // Cap rendering at approximately 60 FPS; this does not prove that the hardware achieves 60 FPS.
    window.setFramerateLimit(60);
    // Disable repeated KeyPressed events when a key is held (real-time polling is unaffected).
    window.setKeyRepeatEnabled(false);
    focused = true;
    resizeView();
}
// Maintain a 16:9 logical view without stretching on monitors with different proportions.
void Game::resizeView()
{
    // Reset the view to the fixed logical coordinate rectangle.
    view.reset({0, 0, Width, Height});
    auto s = window.getSize();
    // Avoid dividing by zero if the window is minimised or has no usable dimensions.
    if (s.x == 0 || s.y == 0)
        return;
    // Convert to float before division so the aspect ratio is not truncated.
    const float aspect = static_cast<float>(s.x) / s.y, logical = Width / Height;
    if (aspect > logical)
    {
        // Wider display: shrink and centre the viewport horizontally (pillarboxing).
        float w = logical / aspect;
        view.setViewport({(1 - w) / 2, 0, w, 1});
    }
    else
    {
        // Narrower display: shrink and centre the viewport vertically (letterboxing).
        float h = aspect / logical;
        view.setViewport({0, (1 - h) / 2, 1, h});
    }
    // Apply the normalised viewport to the window.
    window.setView(view);
}
// Store a temporary on-screen message and its lifetime in seconds.
void Game::tell(const std::string &s, float seconds)
{
    message = s;
    messageTime = seconds;
}


// Consume queued SFML events for window operations and capture of remapped controls.
void Game::pollEvents() {
    // Reset the flag at the beginning of the frame; a captured input must not also navigate a menu.
    bindingEvent = false;

    // Value-initialise the event object before SFML fills it.
    sf::Event e{};

    // Process every queued event, not only the first one.
    while (window.pollEvent(e)) {

        // Close the window in response to the operating system close request.
        if (e.type == sf::Event::Closed)
            window.close();

        if (e.type == sf::Event::Resized)
            resizeView();

        // On focus loss, suppress gameplay input and clear remembered edges and buffered presses.
        if (e.type == sf::Event::LostFocus) {
            focused = false;

            previous.fill(false);
            pending.fill(false);
            menuPrev.fill(false);

            // Pause gameplay automatically so Lyudy is not left fighting while the window is unfocused.
            if (state == State::Playing) {
                state = State::Pause;
                selected = 0;
            }
        }

        // Regaining focus does not automatically resume the game.
        if (e.type == sf::Event::GainedFocus)
            focused = true;

        // Only capture bindings while a settings action is selected for remapping.
        if (state == State::Options && capture >= 0) {

            // Escape cancels capture and is reserved for menu navigation/pause.
            if (e.type == sf::Event::KeyPressed &&
                e.key.code == sf::Keyboard::Escape) {

                capture = -1;
                bindingEvent = true;
            }

            // Accept a valid non-negative SFML keyboard code.
            else if (
                e.type == sf::Event::KeyPressed &&
                e.key.code >= 0
                ) {
                applyBinding(e.key.code);
            }

            // Accept only left or right mouse buttons; translate to the custom integer binding IDs.
            else if (
                e.type == sf::Event::MouseButtonPressed &&
                (e.mouseButton.button == sf::Mouse::Left ||
                    e.mouseButton.button == sf::Mouse::Right)
                ) {
                applyBinding(
                    e.mouseButton.button == sf::Mouse::Left
                    ? 1000 : 1001
                );
            }
        }
    }
}


// Processes all 11 gameplay actions.
void Game::sampleInput() {
    // Loop over the enum indices shared by Settings and the gameplay input arrays.
    for (int i = 0; i < ActionCount; ++i) {

        // Real-time polling: an action is held only while the window has focus and its binding is down.
        held[i] = focused &&
            key(settings.keys[i]);

        // Rising edge: remember a newly pressed action until a fixed simulation step consumes it.
        if (held[i] && !previous[i])
            pending[i] = true;

        // Save this sample for comparison during the next frame.
        previous[i] = held[i];
    }
}
// Update a keyboard/mouse binding without changing gameplay code.
void Game::applyBinding(int code)
{
    // Reference the original array rather than copying it.
    auto& bindings = settings.keys;
    if (capture < 0)
        return;
    // Swap duplicates instead of leaving a different action inaccessible.
    for (int i = 0; i < ActionCount; ++i)
        if (i != capture && bindings[i] == code)
            std::swap(bindings[i], bindings[capture]);
    // Store the requested code; end capture and save the revised preferences.
    bindings[capture] = code;
    capture = -1;
    bindingEvent = true;
    tell(settings.save(folder / "settings.txt") ? "Binding saved." : "Could not write settings.");
}
// Fixed menu controls are separate from remappable gameplay actions.
void Game::menuInput()
{
    using K = sf::Keyboard;
    // Array order: Up, Down, Left, Right, Confirm, Back/Pause.
    const std::array<bool, 6> now = {
    focused && key(K::Up),
    focused && key(K::Down),
    focused && key(K::Left),
    focused && key(K::Right),
    focused && key(K::Enter),
    focused && key(K::Escape)
    };
    // Menu input also uses rising edges to avoid moving through rows every frame.
    std::array<bool, 6> edge{};
    for (std::size_t i = 0; i < now.size(); ++i)
        edge[i] = now[i] && !menuPrev[i];
    menuPrev = now;
    // A captured key must not immediately trigger a menu command.
    if (bindingEvent)
        return;
    // During gameplay, only the fixed pause action is interpreted by this menu function.
    if (state == State::Playing)
    {
        if (edge[5])
        {
            state = State::Pause;
            selected = 0;
            pending.fill(false);
        }
        return;
    }

    // Settings rows: 0 resolution, 1 window mode, 2-12 actions, 13 apply, 14 back.
    if (state == State::Options) {
        // While capturing a binding, pollEvents() handles the next input instead.
        if (capture >= 0)
            return;

        // 11 actions plus two display options, Apply and Back = 15 rows.
        const int count = ActionCount + 4;

        // Escape returns to the screen that opened Settings; it does not undo edited values.
        if (edge[5]) {
            state = optionsReturn;
            selected = 0;
            return;
        }

        // Modulo arithmetic wraps selection from the first row to the last and vice versa.
        if (edge[0])
            optionRow = (optionRow + count - 1) % count;

        if (edge[1])
            optionRow = (optionRow + 1) % count;

        // Right increments, left decrements; if both edges occur, right takes priority.
        int delta = edge[3] ? 1 : edge[2] ? -1 : 0;

        // Cycle resolution indices 0-2. Adding 2 modulo 3 is equivalent to stepping backwards.
        if (optionRow == 0 && (delta || edge[4]))
            settings.resolution =
            (settings.resolution + (delta < 0 ? 2 : 1)) % 3;

        // Use the same wrapping arithmetic for the three display modes.
        if (optionRow == 1 && (delta || edge[4]))
            settings.mode =
            (settings.mode + (delta < 0 ? 2 : 1)) % 3;

        // Subtract the two display rows to map the selected row to an action index.
        if (optionRow >= 2 &&
            optionRow < 2 + ActionCount &&
            edge[4]) {

            capture = optionRow - 2;
        }

        // Apply the requested display configuration by recreating the SFML window.
        if (optionRow == 2 + ActionCount && edge[4]) {

            createWindow();

            tell(settings.save(folder / "settings.txt")
                ? "Display settings applied."
                : "Could not write settings.");
        }

        // Save settings and return to the previous screen. This does not apply an un-applied display change.
        if (optionRow == 3 + ActionCount && edge[4]) {
            settings.save(folder / "settings.txt");
            state = optionsReturn;
            selected = 0;
        }

        return;
    }

    // Each menu state has a different number of choices (victory 2, pause 5, main 4).
    const int count = state == State::Won ? 2 : state == State::Pause ? 5
                                                                      : 4;
    if (edge[0])
        selected = (selected + count - 1) % count;
    if (edge[1])
        selected = (selected + 1) % count;
    // Back resumes from Pause, returns from victory, or closes the main menu.
    if (edge[5])
    {
        if (state == State::Pause)
        {
            state = State::Playing;
            pending.fill(false);
        }
        else if (state == State::Won)
        {
            state = State::Menu;
            selected = 0;
        }
        else
            window.close();
    }
    // Confirm delegates the selected menu action to selectMenu().
    else if (edge[4])
        selectMenu();
}
// Execute the selected command according to the current menu state.
void Game::selectMenu()
{
    if (state == State::Menu)
    {
        // New game overwrites the previous checkpoint with room zero and no items.
        if (selected == 0)
            startNew();
        // Continue reconstructs a valid saved room-start checkpoint rather than an exact live snapshot.
        else if (selected == 1)
        {
            if (saveExists)
                startRoom(checkpoint.room, checkpoint.abilities);
            else
                tell("No saved checkpoint. Start a new game.");
        }
        // Remember the current state so Settings can return to the correct menu.
        else if (selected == 2)
        {
            optionsReturn = state;
            state = State::Options;
            optionRow = 0;
        }
        else
            window.close();
    }
    // Pause commands operate on the live game or its room-start checkpoint.
    else if (state == State::Pause)
    {
        // Resume without replaying buffered gameplay presses.
        if (selected == 0)
        {
            state = State::Playing;
            pending.fill(false);
        }
        // Restart uses the same implementation as New Game.
        else if (selected == 1)
            startNew();
        else if (selected == 2)
        {
            optionsReturn = state;
            state = State::Options;
            optionRow = 0;
        }
        // Save the existing room-start checkpoint; do not serialise exact positions or enemy health.
        else if (selected == 3)
        {
            if (saveCheckpoint())
                tell("Checkpoint saved (room start).");
        }
        // Return to main menu without reconstructing the room yet.
        else
        {
            state = State::Menu;
            selected = 0;
        }
    }
    // Victory menu provides New Game and Main Menu.
    else if (state == State::Won)
    {
        if (selected == 0)
            startNew();
        else
        {
            state = State::Menu;
            selected = 0;
        }
    }
}
// Reset progression while preserving the player's display and control preferences.
void Game::startNew()
{
    checkpoint = {0, 0};
    saveCheckpoint();
    startRoom(0, 0);
}

// Physics and collision detection
// Create platforms
// Parameters: Position X, Position Y, Width, Height and Type Bars?
void Game::addPlatform(float x, float y, float w, float h, bool bars)
{
    // Align physical platform with the graphical platform
    // Box2D expects the centre position; the platform rectangle uses a top-left position.
    auto body = physics.box(x + w / 2, y + h / 2, w, h, false, bars ? Physics::Bars : Physics::Terrain);
    // Adds a platform to the end of the collection.
    platforms.push_back({{x, y, w, h}, body, bars, true});
}

// Create an enemy
void Game::addEnemy(EnemyKind kind, float x, float y, int health, bool shield)
{
    // Adds a Enemy to the end of the collection.
    // Aggregate initialisation follows Enemy member order: kind, state, x, y, origin, cooldown, hurt, hp, shield.
    enemies.push_back({kind, Behaviour::Patrol, x, y, x, .7f, 0.f, health, shield});
}

// Load a room
// index: Which room should be loaded.
// items: Which abilities the player should have at the beginning of that room
void Game::startRoom(int index, int items)
{
	// Reset the physics world and clear all existing platforms, enemies, and bolts
    // Destroying the previous world invalidates its body IDs; replace them before gameplay resumes.
    physics.reset();
    platforms.clear(); // Removes all elements from the collection
    enemies.clear();
    bolts.clear();

	// Reset the game state for the new room
    room = index;
    abilities = items;
    hp = 4;
    gate = -1;

    // Reset gameplay state
    // Ensures that temporary gameplay information 
    // does not accidentally carry over into the next room
    summoned = shadow = anchored = unlocked = collected = doubleUsed = blocked = false;
    facing = 1;
    attackTimer = attackCooldown = invulnerability = hookTimer = 0;
    pending.fill(false);

    //Create the new room's platforms and character bodies
    
    // Walls and Floor
    // Floor begins at y=10 metres; boundary walls sit at x=0 and x=20.
    addPlatform(0, 10, 20, 1.25f);
    addPlatform(-.4f, 0, .4f, 10);
    addPlatform(20, 0, .4f, 10);

    // physics.box(Position X, Position Y, Width, Height, Dynamic?, Category, Mask)
	// Lyudy Mask collides with Terrain and Barred doors
    // Neither player mask accepts the other player category, so they do not collide with each other.
    lyudy = physics.box(1.5f, 9.45f, .58f, 1.0f, true, Physics::Lyudy, Physics::Terrain | Physics::Bars);
	// Shasa Mask collides with Terrain but ignores Barred doors
    shasa = physics.box(1.5f, 9.45f, .55f, .90f, true, Physics::Shasa, Physics::Terrain);
	// Disable Shasa's body initially, as it will be summoned later on
    b2Body_Disable(shasa);

    // Create room for the scenes
    if (room == 0) // Shasa powers
    {
        // Bars wall
        addPlatform(10, 0, .42f, 10, true);
        // Store the last platform index (3), not a Boolean gate state.
        gate = static_cast<int>(platforms.size() - 1);
    }
    if (room == 1) // Shield
    {
		// Add a Mage enemy at position (11, 9.45) with 2 health points
        addEnemy(EnemyKind::Mage, 11, 9.45f, 2);
		// Add a platform at position
        addPlatform(14, 0, .38f, 10);
        // Store the index of the newly added gate in the vector.
        gate = static_cast<int>(platforms.size() - 1);
    }
	if (room == 2) // Sword
    {
		// Add a Canine enemy
        addEnemy(EnemyKind::Canine, 7.5f, 9.55f, 2);
		// Add destructible wall
        addPlatform(13, 0, .52f, 10);
        // Store the index of the newly added breakable wall in the vector.
        gate = static_cast<int>(platforms.size() - 1);
    }
	if (room == 3) // Wings
    {
        // Add a platforms
        // Upper platform holds the Grapple pickup; lower platform is an optional stepping stone.
        addPlatform(9, 7.1f, 4.7f, .28f);
        addPlatform(3.4f, 8.7f, 2.2f, .28f);
    }
	if (room == 4) // Grapple
    {
		// Add Knight and Angel enemies
        addEnemy(EnemyKind::Knight, 7, 9.45f, 3, true);
        addEnemy(EnemyKind::Angel, 15.7f, 9.05f, 5);
    }
    // Switch to Playing only after the world and its objects are ready.
    state = State::Playing;
    selected = 0;
    tell("Bonfire checkpoint - health restored", 2.f);
}

// Opening gates
// Connects gameplay, physics and rendering
void Game::openGate()
{
    // Records that the obstacle has been successfully unlocked
    unlocked = true;
    // gate >= 0 checks that this room has a registered gate; active avoids disabling it twice.
    if (gate >= 0 && platforms[static_cast<std::size_t>(gate)].active)
    {
        // Obtains a reference to the actual platform stored in the vector
        auto &g = platforms[static_cast<std::size_t>(gate)];
        // Removes it from active physical simulation
        b2Body_Disable(g.body);
        // Prevents it from being rendered
        g.active = false;
    // Keep the vector element so other indices do not change.
    }
}

// Saving a checkpoint
bool Game::saveCheckpoint()
{
    // Write the room-start checkpoint and remember whether saving succeeded.
    saveExists = checkpoint.save(folder / "save.txt");
    if (!saveExists)
        tell("Could not save checkpoint to disk.");
    return saveExists;
}

// Advance the linear sequence of rooms, or switch to the victory screen after the final room.
void Game::nextRoom()
{
    if (room >= 4)
    {
        // Final Scene defeated, Won the Game
        state = State::Won;
        selected = 0;
        return;
    }
    // Creates a checkpoint for the following room
    // Left shift: 1 << 2 gives binary 0100 (4); subtract 1 to get 0011 (3).
    // Sequential progression lets us reconstruct all earlier unlocked abilities.
    // For example, entering room index 3 produces mask 7 = Shield | Sword | Wings.
    checkpoint = {room + 1, (1 << (room + 1)) - 1};
    saveCheckpoint();
    // loads the new room
    startRoom(checkpoint.room, checkpoint.abilities);
}

// Returns the active character's body ID based on whether the player is controlling Shasa or Lyudy (Shadow?)
// If shadow is true return Shasa's body ID, otherwise return Lyudy's body ID
b2BodyId Game::activeBody() const { return shadow ? shasa : lyudy; }

// Death and respawning
void Game::damage()
{
    // Ignore hits while Lyudy is invulnerable; otherwise apply one damage point.
    if (invulnerability > 0)
        return;
    // Subtract exactly one health point and start a 1.1-second protection timer.
    --hp;
    invulnerability = 1.1f;
    // Rebuild the room if health reaches zero.
    if (hp <= 0)
    {
        // Respawn
        startRoom(checkpoint.room, checkpoint.abilities);
        tell("Lyudy fell. Returned to the bonfire.", 3);
    }
    else
        // Non-fatal hit: keep the current room and show feedback.
        tell("Lyudy was hurt!");
}

// One fixed gameplay update. All timers and velocities use simulation seconds/metres, not screen pixels.
void Game::update(float dt)
{
    // Advance gameplay time for patrol animation and colour effects; it is not wall-clock time.
    elapsed += dt;
    // Clamp countdown timers to zero so they never become negative.
    messageTime = std::max(0.f, messageTime - dt);
    //Sword attack visual effect
    attackTimer = std::max(0.f, attackTimer - dt);
    // Minimum delay between player attacks
    attackCooldown = std::max(0.f, attackCooldown - dt);
    // Protection after Lyudy takes damage
    invulnerability = std::max(0.f, invulnerability - dt);
    // Decrease the remaining duration of the grapple pull.
    hookTimer = std::max(0.f, hookTimer - dt);

    // Summoning and switching Shasa
    if (pressed[Switch])
    {
        // Check if Shasa is present in the world
        if (!summoned) //If it is not present
        {
			// Get Lyudy's position and set Shasa's position to match it
            auto p = b2Body_GetPosition(lyudy);
            // Identity rotation means no rotation; reuse the existing disabled body instead of allocating another.
            b2Body_SetTransform(shasa, p, b2Rot_identity);

            // When teleport Shasa's body clear her previous velocity
            b2Body_SetLinearVelocity(shasa, {0, 0});
            // Enable her physics body
            b2Body_Enable(shasa);

			// Set the state of Shasa to summoned and controlled by the player
            summoned = true;
            shadow = true;
            // Initializee Shasa State
            anchored = false;
            doubleUsed = false;
        }
        else // If it is present
        {
			// Switch control between Lyudy and Shasa
            shadow = !shadow;
            // Reset the shared air-jump flag on switching (not just on landing).
            doubleUsed = false;
        }
    }

    // Recalling Shasa
    // When recall button press and Shasa is present
    if (pressed[Recall] && summoned)
    {
        // Disable Shasa's physics body and reset her state.
        b2Body_Disable(shasa);
        summoned = shadow = anchored = false;
		// Reset Shasa's gravity scale to normal
        b2Body_SetGravityScale(shasa, 1);
    }

	// Shasa's anchor transformation
    if (shadow && pressed[Anchor])
    {
		// Update the anchored state
        anchored = !anchored;
		// Set Shasa's gravity scale based on the anchored state
		// gravity 0 (no gravity)
        // Gravity scale 1 restores normal world gravity; scale 0 removes gravity for the anchor.
        b2Body_SetGravityScale(shasa, anchored ? 0.f : 1.f);
    }

    // Stop inactive characters horizontally; vertical motion continues under gravity unless anchored.
	if (summoned && !shadow) // If Shasa is summoned but not controlled by the player
    {
        // Preserve Shasa's vertical velocity unless anchored; anchored gravity is zero.
        auto v = b2Body_GetLinearVelocity(shasa);
        b2Body_SetLinearVelocity(shasa, {0, anchored ? 0.f : v.y});
    }
	if (shadow) // If the player is controlling Shasa
    {
		// Lyudy horizontal movement is stopped but he still obeys gravity
        auto v = b2Body_GetLinearVelocity(lyudy);
        b2Body_SetLinearVelocity(lyudy, {0, v.y});
    }

	// Get the active character's body ID, position, and linear velocity
    auto body = activeBody();
    auto p = b2Body_GetPosition(body);
    auto v = b2Body_GetLinearVelocity(body);

    // Saving at a bonfire
    // Only Lyudy may use the bonfire. The distance test uses the room spawn location.
    if (!shadow && pressed[Interact] && near(p, 1.5f, 9.45f, 1.0f))
    {
        // Restore all four health points before attempting the save.
        hp = 4;
        if (saveCheckpoint())
            tell("Bonfire: healed and checkpoint saved.");
    }

    // Walking, sprinting and crouching
    // Determining the movement direction
	// 0 Stop, -1 Left, 1 Right, Left + Right = Stop)
    const float move = (held[Right] ? 1.f : 0.f) - (held[Left] ? 1.f : 0.f);
    // Update Facing direction when the character is moving
    // Store the direction the character faced after they stop
    if (move != 0)
        facing = move > 0 ? 1 : -1;

    // Jumping and double jumping
    const bool grounded = physics.grounded(body);
    if (grounded)
		// Reset Double Jump when the character is on the ground
        doubleUsed = false;
    // Horizontal velocity
    // move: Movement direction
	// Sprint: Sprinting or walking speed
    // Lyudy's crouching speed multiplier (Anchor behavior)
    // Direct horizontal velocity gives responsive controls. Crouch slows Lyudy but does not resize his collider.
    v.x = move * (held[Sprint] ? 6.1f : 4.2f) * (held[Anchor] && !shadow ? .45f : 1.f);



    // Jumping and double jumping
    if (pressed[Jump] && !(shadow && anchored))
    {
        // Both characters can jump when supported by the ground.
        if (grounded)
        {
            // Negative vertical velocity moves the character upwards.
            v.y = -8.5f;
        }

        // Only Shasa can perform an additional airborne jump.
        // Wings must be unlocked and the extra jump must be unused.
        else if (shadow && (abilities & Wings) && !doubleUsed)
        {
            v.y = -8.5f;

            // Prevent additional airborne jumps until the flag is reset.
            doubleUsed = true;
        }
    }


    // Hovering
    // Shasa, Wings unlocked, jump button is held and is not hovering (speed fall > 1.5f)
    // Limit downward speed before the physics step. Gravity still acts during the subsequent step.
    if (shadow && (abilities & Wings) && held[Jump] && v.y > 1.5f)
        v.y = 1.5f;

	// Grappling Anchor
    if (shadow && anchored)
		// Set Shasa's velocity to zero when she is anchored
        v = {0, 0};

    // Grappling
	// Lyudy, Grapple button pressed and Grapple ability unlocked
    if (!shadow && pressed[Grapple] && (abilities & Hook))
    {
        // Track whether a shield was removed; enemy disarming takes priority over pulling.
        bool hit = false;
        // Try to disarm a shielded enemy first.
        // Check every enemy in enemies vector
        for (auto &e : enemies)
            // Check the facing direction  
            // positive enemy is in front of Lyudy, negative behind
            // Check living shielded enemies within horizontal/vertical range and in front of Lyudy.
            if (e.hp > 0 && e.shield && std::abs(e.x - p.x) < 5.5f && std::abs(e.y - p.y) < 1.5f && (e.x - p.x) * facing >= 0)
            {
				// Remove the shield from the enemy
                e.shield = false;
				// Set hit to true to indicate that a shield was hit
                hit = true;
                tell("Knight shield removed!");
                // Disarm only the first eligible enemy.
                break;
            }
		// Grapple a Shasa
        // Only try the anchor if no enemy shield was removed and Shasa is summoned and anchored.
        if (!hit && summoned && anchored)
        {
			// Get Shasa's position
            auto a = b2Body_GetPosition(shasa);
            // It is in range of the grapple
            // The anchor must initially be within seven metres; there is no raycast or physical rope joint.
            if (distance(p, a.x, a.y) < 7.f)
                // Active the grapple
                hookTimer = .45f;
        }
    }

    // Pulling Lyudy towards Shasa
	// Lyudy, Grapple actives, Shasa is present and Anchor stated
    // Recalculate direction each fixed update while the timed pull is active.
    if (!shadow && hookTimer > 0 && summoned && anchored)
    {
		// Get Shasa's position
        auto a = b2Body_GetPosition(shasa);
		// Calculate the distance between Lyudy and Shasa
        float d = distance(p, a.x, a.y);
        // Normalise displacement by distance, then multiply by the target speed (11 m/s).
        if (d > .5f)
            v = {(a.x - p.x) / d * 11, (a.y - p.y) / d * 11};
        else
			// When Lyudy is close enough to Shasa, stop the grapple
            hookTimer = 0;
    }

    // Applies the calculated velocity to the active character
    // Pass velocity in metres per second to Box2D; do not multiply by dt here.
    b2Body_SetLinearVelocity(body, v);

    // Sword combat
    // Lyudy active, Sword unlocked, new attack press and expired cooldown.
    if (!shadow && (abilities & Sword) && pressed[Attack] && attackCooldown <= 0)
    {
        // Inicialized the attack attribute
        // Sword attack visual effect
        // Visual effect lasts 0.18 s, shorter than the 0.35 s attack cooldown.
        attackTimer = .18f;
        // Minimum delay between player attacks
        attackCooldown = .35f;

        //Check if it hit a enemy
        // The loop can damage multiple eligible enemies; hits use coordinate checks, not a sword collider.
        for (auto &e : enemies)
            if (e.hp > 0 && 
                // Enemy recovery
                e.hurt <= 0 &&
                // Attack range
                //Horizontal range
                std::abs(e.x - p.x) < 1.65f && 
                // Vertical range
                std::abs(e.y - p.y) < 1.5f && 
                // Directional requirement
                // Permit a small 0.25 m tolerance behind Lyudy.
                (e.x - p.x) * facing >= -.25f){

                //If the enemy has a shield
                if (e.shield)
                    tell("The shield holds. Use the grapple!");
                else
                {
                    // Apply one point of damage.
                    --e.hp;
                    // Enemy enters a recovery period for 0.3 seconds
                    e.hurt = .3f;
                    // Health is zero, its state becomes Defeated.
                    e.state = e.hp == 0 ? Behaviour::Defeated : Behaviour::Hurt;
                }
            }

        // Wall destruction is also inside the valid sword-attack branch.
        // Check if Lyudy defeated the Canine and attack the wall
        if (room == 2 && 
            !unlocked && 
            std::abs(p.x - 13.f) < 1.8f &&
            facing == 1 && 
            // Return true when none of the elements satisfy the given condition
            std::none_of(
                enemies.begin(), 
                enemies.end(), 
                // [] Capture list — no surrounding variables are captured
                // const Enemy& e	Receive an enemy by read-only reference
                // return e.hp > 0;	Check whether the enemy is alive
                [](const Enemy &e){ 
                    return e.hp > 0; 
                }
            )){
            // The wall is disabled only after all living enemies are gone and Lyudy strikes near it facing right.
            openGate();
            tell("The cracked wall crumbles.");
        }
    }

    // Update physics
    // Box2D integrates velocity, gravity and contacts using the fixed timestep.
    physics.step(dt);

    // Read fresh positions after physics before checking room triggers.
    p = b2Body_GetPosition(activeBody());
    auto l = b2Body_GetPosition(lyudy);
    // room == 0 ?
    // shadow is Shasa?
    // near(p, 13.4f, 9.45f, 1.f) is Shasa near the shadow seal?
    // abs(l.x - 4.f) < .75f is Lyudy  horizontally aligned with the pressure plate?
    // l.y > 9.f is Lyudy is near floor level?
    // !unlocked is the Puzzle not solved?
    if (room == 0 && shadow && near(p, 13.4f, 9.45f, 1.f) && std::abs(l.x - 4.f) < .75f && l.y > 9.f && !unlocked)
    {
        openGate();
        tell("Shadow seal released. Both can pass!");
    }
	// Check if Lyudy is near the Shield pickup
    if (room == 0 && unlocked && !shadow && !collected && near(l, 16.5f, 9.35f, 1.f))
    {
        // Unlock Shield
        // Bitwise OR adds the Shield bit without removing earlier abilities.
        abilities |= Shield;
        collected = true;
        tell("SHIELD acquired!");
    }

    // Room index 1 (second room): a successful projectile block opens the Mage gate.
    // blocked is a latched event set by a projectile block; updateEnemies runs later in this step.
    if (room == 1 && blocked && !unlocked)
        openGate();
    if (room == 1 && unlocked && !shadow && !collected && near(l, 16.3f, 9.35f, 1.f))
    {
        // Unlock Sword
        abilities |= Sword;
        collected = true;
        tell("SWORD acquired!");
    }
    // Room index 2 (third room): pick up Wings after the cracked wall opens.
    if (room == 2 && unlocked && !shadow && !collected && near(l, 16.2f, 9.35f, 1.f))
    {
        // Unlock Wings for Shasa; hovering is available, but see the duplicated air-jump condition above.
        abilities |= Wings;
        collected = true;
        tell("WINGS acquired! Shasa can double jump and hover.");
    }

    // Room index 3 (fourth room): collect the grapple as Shasa.
    // Only the active shadow can collect the elevated grapple pickup.
    if (room == 3 && shadow && !collected && near(p, 11.8f, 6.55f, .85f))
    {
        // Unlock the Grapple
        abilities |= Hook;
        collected = true;
        tell("GRAPPLE acquired! Switch back to Lyudy.");
    }

    // Avoid continuing the old room's progression logic using stale data
    const int oldRoom = room;
    const int oldHp = hp;
    // Process AI and projectiles after movement and pickups; damage always targets Lyudy.
    // function controls all enemy behaviour and projectile simulation
    updateEnemies(dt);
    // Enemy damage may have reset the room after a fatal hit; discard stale positions.
    if (room != oldRoom || (oldHp == 1 && hp == 4))
        return;

    // Completing rooms and winning the game
    if (room == 4)
        // In the final room, completing the objective means no living enemies remain.
        collected = std::none_of(enemies.begin(), enemies.end(), [](const Enemy &e)
                                 { return e.hp > 0; });
    // !shadow: Lyudy? 
    // collected room's objective completed? 
    // l.x > 18.65f: Lyudy has reached the exit region on the right.
    // l.y > 8.5f: Lyudy is near the floor, rather than high in the air.
    // Exits require Lyudy, the completed objective and the right-side floor region.
    if (!shadow && collected && l.x > 18.65f && l.y > 8.5f)
        nextRoom();
}

// Controls all enemy behaviour and projectile simulation
void Game::updateEnemies(float dt)
{
    // Retrieve Lyudy's position, not the active character's position
    const auto p = b2Body_GetPosition(lyudy);

	// Check if Lyudy, Shield unlocked and is holding block button
    const bool guard = !shadow && (abilities & Shield) && held[Block];

    // Accumulate hits so damage() is called at most once per simulation step.
    bool hit = false;

    // Update the enemies
    // The range-based loop gives us access to each enemy through a reference
    for (auto &e : enemies)
    {
        if (e.hp <= 0)
            // Skip this enemy and advance to the next iteration.
            continue;
        // Both timers advance even while the enemy is recovering.
        e.hurt = std::max(0.f, e.hurt - dt);
        // Update timers
        // std::max() prevents the timer from becoming negative
        // Delay between enemy attack attempts
        e.cooldown = std::max(0.f, e.cooldown - dt);
        if (e.hurt > 0)
        {
            e.state = Behaviour::Hurt;
            // Skip normal AI until the hurt timer expires.
            continue;
        }
        // Detection ranges
        // Enemy calculates the horizontal and vertical separation between itself and Lyudy
        float dx = p.x - e.x, dy = std::abs(p.y - e.y);

        // Melee AI — Canine and Knight
        if (e.kind == EnemyKind::Canine || e.kind == EnemyKind::Knight)
        {
            // Attack has priority: within one metre on both axes.
            if (std::abs(dx) < 1.0f && dy < 1.0f)
            {
                e.state = Behaviour::Attack;
                if (e.cooldown <= 0)
                {
                    // Guard is omnidirectional in this prototype; no shield-facing test is applied.
                    if (!guard)
                        hit = true;
                    e.cooldown = 1.1f;
                }
            }
            // Chase region is rectangular, not a circular distance test.
            else if (std::abs(dx) < 4.5f && dy < 2.f)
            {
                // Chasing the player
                e.state = Behaviour::Chase;
                // Enemies use manually integrated positions, so multiply speed by dt to get displacement.
                e.x += sign(dx) * (e.kind == EnemyKind::Canine ? 2.3f : 1.25f) * dt;
            }
            else
            {
                // Patrolling
                // The sine function oscillates between −1 and +1
                // Creating a back-and-forth movement
                e.state = Behaviour::Patrol;
                // e.origin: Centre of the patrol
                // elapsed:	Elapsed gameplay time
                // 0.75 rad/s: Angular frequency
                // 1.25f: Maximum displacement
                // Patrol is computed from the original position; returning to Patrol can snap the enemy back.
                e.x = e.origin + std::sin(elapsed * .75f) * 1.25f;
            }
        }
        else
        {
            // Ranged AI — Mage and Angel
            // Ranged enemies remain stationary and fire horizontally, with no line-of-sight check.
            e.state = Behaviour::Attack;
            // Check if the attack is in cooldown
            if (e.cooldown <= 0)
            {
                // Angel projectiles are 25% faster
                // Append a Bolt with spawn x/y and signed horizontal speed; sign(0) fires right.
                bolts.push_back({e.x, e.y + .05f, sign(dx) * (e.kind == EnemyKind::Angel ? 5.f : 4.f)});
                // Angel fires 32% more frequently 
                e.cooldown = e.kind == EnemyKind::Angel ? 1.25f : 1.65f;
            }
        }
        // Keep enemies within room bounds; this is not terrain collision or pathfinding.
        e.x = std::clamp(e.x, 1.0f, 18.5f);
    }

    // Projectile movement and collision detection
    for (auto &b : bolts)
    {
        // Integrate the projectile position manually; these bolts are not Box2D bodies.
        b.x += b.vx * dt;
        // Use a centre-distance radius of 0.58 metres against Lyudy only.
        if (near(p, b.x, b.y, .58f))
        {
            // A successful guard blocks the projectile; otherwise mark Lyudy for damage.
            if (guard)
            {
                // Latch a successful block for the room puzzle (it can open the gate on the next update).
                blocked = true;
                tell("Projectile blocked!");
            }
            else
                hit = true;
            // Marked for removal
            // Places it outside the valid room boundaries, so the cleanup operation can remove it
            b.x = -99;
        }
    }

    // Removes projectiles that hit the player or travelled outside the room
    // Erase-remove idiom: compact surviving elements, then erase the unwanted tail.
    bolts.erase(
        // Moves retained elements towards the beginning of the vector 
        // and returns an iterator marking the new logical end
        std::remove_if(
            bolts.begin(), 
            bolts.end(), 
            [](const Bolt &b){ 
                return b.x < 0 || b.x > 20; 
            }
        ),

        bolts.end()
    );
    // Apply damage once after the loops; a fatal hit can clear the enemy and bolt vectors.
    if (hit)
        damage();
}
// --- Rendering helpers ---
// Draw a filled rectangle from its top-left position in logical pixels.
void Game::rect(float x, float y, float w, float h, sf::Color color)
{
    // Construct a temporary SFML shape; draw submits it to the window.
    sf::RectangleShape r({w, h});
    r.setPosition(x, y);
    r.setFillColor(color);
    window.draw(r);
}
// Draw a circle using its centre rather than the default top-left origin.
void Game::circle(float x, float y, float r, sf::Color color)
{
    // Approximate the circle with 28 points; higher counts produce smoother geometry.
    sf::CircleShape s(r, 28);
    // Move the local origin to the centre so x and y represent the centre.
    s.setOrigin(r, r);
    s.setPosition(x, y);
    s.setFillColor(color);
    window.draw(s);
}
// Draw a string at a specified logical position and character size.
void Game::label(const std::string &s, float x, float y, unsigned size, sf::Color color)
{
    // The temporary text object references the persistent Game::font member.
    sf::Text t(s, font, size);
    t.setFillColor(color);
    t.setPosition(x, y);
    window.draw(t);
}
// Draw text horizontally centred in the logical view.
void Game::centered(const std::string &s, float y, unsigned size, sf::Color color)
{
    sf::Text t(s, font, size);
    t.setFillColor(color);
    // Use the visible glyph bounds rather than guessing text width from character count.
    auto b = t.getLocalBounds();
    // Subtract the local left offset to centre the actual glyph rectangle.
    t.setPosition((Width - b.width) / 2 - b.left, y);
    window.draw(t);
}
// Render either character using simple geometric placeholder art and gameplay flags.
void Game::drawPerson(b2BodyId body, bool isShadow, bool active)
{
    // Retrieve the physical position from Box2D and convert it to SFML coordinates.
    auto p = b2Body_GetPosition(body);
    float x = p.x * Scale, y = p.y * Scale;


    // Gold marker identifies the currently controlled character.
    if (active)
    {
        circle(x, y - 43, 4, Gold);
    }
    // Shasa: translucent aura, body shape, eyes and optional wings.
    if (isShadow)
    {
        circle(x, y + 1, 32, sf::Color(102, 62, 163, 70));
        // Anchored form uses rectangular shapes instead of the normal shadow silhouette.
        if (anchored)
        {
            rect(x - 18, y - 25, 36, 49, sf::Color(95, 65, 141));
            rect(x - 11, y - 18, 22, 35, Violet);
        }
        else
        {
            circle(x, y - 7, 19, sf::Color(51, 33, 75));
            rect(x - 12, y - 8, 24, 35, sf::Color(51, 33, 75));
        }
        // Small pale circles form the eyes in both shadow forms.
        circle(x - 6, y - 13, 3, Pale);
        circle(x + 6, y - 13, 3, Pale);
        // Draw wings whenever the Wings bit is present in the shared ability mask.
        if (abilities & Wings)
        {
            // Three local points create a triangular convex shape.
            sf::ConvexShape wing(3);
            wing.setPoint(0, {0, 0});
            wing.setPoint(1, {-35, -16});
            wing.setPoint(2, {-20, 15});
            wing.setPosition(x - 7, y);
            wing.setFillColor(sf::Color(148, 112, 222, 180));
            window.draw(wing);
            // Mirror the same triangle horizontally to draw the opposite wing.
            wing.setScale(-1, 1);
            wing.setPosition(x + 7, y);
            window.draw(wing);
        }
        label("Shasa", x - 27, y + 31, 14, Violet);
    }
    else
    {
        // Alternate armour colour while invulnerable; elapsed * 12 selects a flashing phase.
        sf::Color armor = invulnerability > 0 && static_cast<int>(elapsed * 12) % 2 == 0 ? sf::Color(240, 128, 114) : sf::Color(158, 178, 186);
        // Simple original geometric placeholder art, replaceable with sprites later.
        // All offsets are relative to Lyudy's physical centre; draw legs, torso, helmet and belt.
        rect(x - 15, y + 7, 12, 24, Stone);
        rect(x + 3, y + 7, 12, 24, Stone);
        rect(x - 20, y - 10, 40, 28, armor);
        rect(x - 15, y - 13, 30, 23, sf::Color(92, 109, 126));
        circle(x, y - 23, 15, armor);
        rect(x - 11, y - 25, 22, 6, Ink);
        rect(x - 21, y + 9, 42, 5, Gold);
        // Draw the unlocked sword on the side indicated by the shared facing variable.
        if (abilities & Sword)
        {
            rect(x + facing * 18 - 2, y - 24, 4, 38, Gold);
            rect(x + facing * 18 - 9, y + 10, 18, 3, Pale);
        }
        // The shield graphic appears only while Lyudy is active and guarding.
        if ((abilities & Shield) && !shadow && held[Block])
        {
            rect(x + facing * 24 - 6, y - 24, 12, 48, Gold);
            rect(x + facing * 24 - 4, y - 19, 8, 38, Stone);
        }
        // Show a temporary translucent attack area; actual damage is determined in update().
        if (attackTimer > 0)
        {
            sf::CircleShape a(43, 40);
            a.setOrigin(43, 43);
            a.setPosition(x + facing * 46, y - 7);
            a.setFillColor(sf::Color(238, 196, 114, 40));
            a.setOutlineThickness(2);
            a.setOutlineColor(Gold);
            window.draw(a);
        }
        label("Lyudy", x - 27, y + 32, 14, Mist);
    }
}

// Draw the level in back-to-front order: scenery, active objects, characters, effects, HUD.
void Game::drawLevel()
{
    rect(0, 0, Width, Height, Ink);
    // Repeating arches and masonry silhouettes; separate shape draw calls, not geometry batching.
    for (int i = 0; i < 9; ++i)
    {
        // Repeated x offsets place nine decorative arches; there is no physics body for the scenery.
        float x = static_cast<float>(i) * 165.f - 40;
        rect(x, 130, 124, 510, sf::Color(23, 32, 45));
        circle(x + 62, 130, 62, sf::Color(23, 32, 45));
        rect(x + 15, 133, 94, 500, sf::Color(16, 24, 35));
        circle(x + 62, 133, 47, sf::Color(16, 24, 35));
        rect(x - 8, 84, 9, 556, sf::Color(35, 43, 56));
    }
    // Read platforms by const reference; omit any disabled gate or broken wall.
    for (const auto &p : platforms)
        if (p.active)
        {
            // Draw the platform
            auto r = p.rect;
            // Convert world geometry from metres to logical pixels before drawing.
            float x = r.left * Scale, y = r.top * Scale, w = r.width * Scale, h = r.height * Scale;
            rect(x, y, w, h, p.bars ? sf::Color(94, 104, 127) : Stone);
            // Add vertical bar detail and horizontal gold crossbars.
            if (p.bars)
            {
                rect(x + 4, y, 5, h, Ink);
                rect(x + w - 9, y, 5, h, Ink);
                for (float j = 0; j < h; j += 90)
                    rect(x - 3, y + j, w + 6, 5, Gold);
            }
            // Normal terrain gets a top highlight and masonry joints.
            else
            {
                rect(x, y, w, 4, sf::Color(95, 109, 121));
                for (float j = 20; j < w; j += 64)
                    rect(x + j, y + 5, 2, std::max(0.f, h - 5), sf::Color(34, 42, 55));
            }
        }
    // Bonfire is the spawn/checkpoint marker.
    circle(1.5f * Scale, 9.8f * Scale, 21, sf::Color(244, 129, 68, 35));
    circle(1.5f * Scale, 9.8f * Scale, 10, sf::Color(241, 150, 63));
    circle(1.5f * Scale, 9.72f * Scale, 5, Gold);
    // Only the first room contains the cooperative pressure plate and shadow seal puzzle.
    if (room == 0)
    {
        const auto l = b2Body_GetPosition(lyudy);
        // Use the same position conditions as the gameplay trigger to highlight the pressure plate.
        bool plate = std::abs(l.x - 4.f) < .75f && l.y > 9.f;
        rect(3.3f * Scale, 9.94f * Scale, 1.4f * Scale, 5, plate ? Gold : Mist);
        label("PRESSURE PLATE", 3.f * Scale, 8.65f * Scale, 14, Mist);
        circle(13.4f * Scale, 9.45f * Scale, 29, sf::Color(166, 119, 237, 55));
        // Change the seal colour when the puzzle is unlocked.
        circle(13.4f * Scale, 9.45f * Scale, 14, unlocked ? Gold : Violet);
        label("SHADOW SEAL", 12.45f * Scale, 8.55f * Scale, 15, Violet);
    }

    // Label the cracked wall only while it is present.
    if (room == 2 && !unlocked)
        label("CRACKED WALL", 12.3f * Scale, 8.2f * Scale, 14, Gold);
    if (room < 4 && !collected)
    {
        // Draw the current room's ability pickup
        // Choose the pickup coordinates for the current room (same positions as update()).
        const float ix = room == 3 ? 11.8f : room == 0 ? 16.5f
                                         : room == 1   ? 16.3f
                                                       : 16.2f,
                    iy = room == 3 ? 6.55f : 9.35f;
        circle(ix * Scale, iy * Scale, 22, sf::Color(237, 196, 114, 40));
        // Rotate a square 45 degrees about its centre to create a diamond pickup icon.
        sf::RectangleShape diamond({16, 16});
        diamond.setOrigin(8, 8);
        diamond.setPosition(ix * Scale, iy * Scale);
        diamond.setRotation(45);
        diamond.setFillColor(Gold);
        window.draw(diamond);
        label(ItemNames[room], ix * Scale - 28, iy * Scale - 44, 15, Gold);
    }
    // Exit is unlocked by the current room's objective.
    // The exit is a visual marker; gameplay checks position and objective flags, not a door collider.
    rect(18.85f * Scale, 8.1f * Scale, 1.04f * Scale, 1.9f * Scale, collected ? sf::Color(62, 100, 86) : sf::Color(57, 61, 74));
    rect(18.85f * Scale, 8.1f * Scale, 1.04f * Scale, 4, collected ? Gold : Mist);
    label(collected ? "EXIT" : "LOCKED", 18.8f * Scale, 7.65f * Scale, 14, collected ? Gold : Mist);
    // Draw only living enemies; keep defeated entries in the vector for progression checks.
    for (const auto &e : enemies)
        if (e.hp > 0)
        {
            float x = e.x * Scale, y = e.y * Scale;
            // Use a pale hurt colour, otherwise choose colour based on enemy kind.
            sf::Color c = e.hurt > 0 ? Pale : e.kind == EnemyKind::Angel ? Gold
                                          : e.kind == EnemyKind::Mage    ? Violet
                                                                         : sf::Color(156, 85, 85);
            // Canine uses a low quadruped silhouette; other enemies use humanoid shapes.
            if (e.kind == EnemyKind::Canine)
            {
                rect(x - 25, y - 10, 48, 26, c);
                circle(x - 24, y - 12, 12, c);
                rect(x - 19, y + 10, 8, 15, c);
                rect(x + 15, y + 10, 8, 15, c);
            }
            else
            {
                rect(x - 17, y - 9, 34, 36, c);
                circle(x, y - 22, 16, c);
                rect(x - 8, y - 25, 16, 5, Ink);
            }
            // The Angel has mirrored triangular wings to distinguish it from other enemies.
            if (e.kind == EnemyKind::Angel)
            {
                sf::ConvexShape w(3);
                w.setPoint(0, {0, 0});
                w.setPoint(1, {-51, -37});
                w.setPoint(2, {-39, 24});
                w.setPosition(x - 12, y - 6);
                w.setFillColor(Pale);
                window.draw(w);
                w.setScale(-1, 1);
                w.setPosition(x + 12, y - 6);
                window.draw(w);
            }
            // Draw a shield while the enemy still has one.
            if (e.shield)
                rect(x - 30, y - 26, 10, 48, Gold);
            // Draw one small red health segment per remaining enemy HP.
            for (int j = 0; j < e.hp; ++j)
                rect(x - 18 + j * 9, y - 51, 7, 4, sf::Color(236, 104, 99));
            const char *n = e.kind == EnemyKind::Mage ? "Mage" : e.kind == EnemyKind::Canine ? "Canine"
                                                             : e.kind == EnemyKind::Knight   ? "Knight"
                                                                                             : "Angel";
            label(n, x - 20, y + 28, 14, Mist);
        }
    // Draw bolts as glowing circles using the same world-to-pixel scale.
    for (const auto &b : bolts)
    {
        circle(b.x * Scale, b.y * Scale, 12, sf::Color(239, 137, 78, 70));
        circle(b.x * Scale, b.y * Scale, 6, Gold);
    }
    // Only render Shasa when summoned; Lyudy is always present.
    if (summoned)
        drawPerson(shasa, true, shadow);
    drawPerson(lyudy, false, !shadow);
    // Draw a line between character centres while the grapple timer is active and Shasa is summoned.
    if (hookTimer > 0 && summoned)
    {
        auto a = b2Body_GetPosition(lyudy), b = b2Body_GetPosition(shasa);
        // Two SFML vertices form the visual grapple line; it is not a physical constraint.
        sf::Vertex line[] = {sf::Vertex({a.x * Scale, a.y * Scale}, Gold), sf::Vertex({b.x * Scale, b.y * Scale}, Gold)};
        window.draw(line, 2, sf::Lines);
    }
    // HUD overlay: draw after the world so it stays on top of the scene.
    rect(0, 0, Width, 112, sf::Color(8, 13, 21, 244));
    rect(0, 111, Width, 1, Stone);
    // Display current room and active character.
    label(RoomNames[room], 26, 10, 21, Gold);
    label(shadow ? "SHASA / SHADOW" : "LYUDY / SOLDIER", 26, 40, 17, Mist);
    // Four health slots: red for current HP, stone for missing HP.
    for (int i = 0; i < 4; ++i)
        circle(32 + i * 25.f, 86, 8, i < hp ? sf::Color(218, 92, 92) : Stone);
    // One inventory panel per ability bit; highlight earned abilities in gold.
    for (int i = 0; i < 4; ++i)
    {
        float x = 445 + i * 195.f;
        rect(x, 22, 179, 45, sf::Color(27, 35, 47));
        label(ItemNames[i], x + 13, 33, 18, (abilities & (1 << i)) ? Gold : sf::Color(91, 104, 116));
    }
    // Choose contextual instructions from room index and objective flags.
    std::string hint;
    if (room == 0)
        hint = !unlocked ? "Stand Lyudy on the plate. Summon Shasa, cross the bars, touch the seal." : "Switch to Lyudy, collect the shield and reach the exit.";
    if (room == 1)
        hint = !unlocked ? "Hold block as Lyudy to stop a fireball and open the gate." : "Collect the sword beyond the gate. Reach the exit.";
    if (room == 2)
        hint = !unlocked ? "Defeat the canine, then strike the cracked wall from the left." : "Collect the wings and reach the exit.";
    if (room == 3)
        hint = !collected ? "Use Shasa's double jump to reach the high grapple pickup." : "Return control to Lyudy and reach the exit.";
    if (room == 4)
        hint = !collected ? "Use the grapple on the knight's shield. Defeat the knight and Angel." : "The way to freedom is open. Reach the exit.";
    label(hint, 26, 119, 19, Pale);
    // Display temporary feedback only while its timer is positive.
    if (messageTime > 0)
        centered(message, 160, 23, Gold);
    // Footer controls are generated from the current keyboard/mouse binding names.
    rect(0, 665, Width, 55, sf::Color(8, 13, 21, 245));
    std::string keys = keyName(settings.keys[Left]) + " / " + keyName(settings.keys[Right]) + " Move   " + keyName(settings.keys[Jump]) + 
        " Jump   " + keyName(settings.keys[Switch]) + " Switch   " + keyName(settings.keys[Block]) + " Block   " + keyName(settings.keys[Attack]) + 
        " Attack   " + keyName(settings.keys[Grapple]) + " Grapple   Esc Pause";
    label(keys, 24, 675, 16, Mist);
    label(keyName(settings.keys[Interact]) + " Bonfire   " + keyName(settings.keys[Anchor]) + " Anchor / crouch   " + keyName(settings.keys[Recall]) + 
        " Recall", 24, 696, 12, Mist);
}
// Draw main, pause and victory screens using the same menu renderer.
void Game::drawMenu()
{
    if (state == State::Pause)
    {
        // Draw the frozen gameplay scene, then a translucent dark overlay.
        drawLevel();
        rect(0, 0, Width, Height, sf::Color(4, 7, 13, 218));
    }
    else
    {
        // Main and victory use decorative arches instead of the gameplay background.
        rect(0, 0, Width, Height, Ink);
        for (int i = 0; i < 6; ++i)
        {
            float x = 70 + i * 220.f;
            rect(x, 180, 110, 540, sf::Color(22, 30, 44));
            circle(x + 55, 180, 55, sf::Color(22, 30, 44));
        }
    }
    // Select title and subtitle based on the application state.
    if (state == State::Menu)
    {
        centered("ABYSS' DAUGHTER", 92, 61, Gold);
        centered("Escape the Trench Prison", 172, 24, Mist);
    }
    if (state == State::Pause)
        centered("PAUSED", 98, 56, Gold);
    if (state == State::Won)
    {
        centered("FREEDOM", 95, 65, Gold);
        centered("Lyudy and Shasa have escaped the Trench Prison.", 178, 24, Pale);
    }
    // Menu choice order matches selectMenu() and menuInput().
    const std::vector<std::string> choices = state == State::Menu ? std::vector<std::string>{
        "New game", saveExists ? "Continue" : "Continue (no save)", "Settings", "Quit"
    } : state == State::Pause ? std::vector<std::string>{
        "Resume", "Restart game", "Settings", "Save checkpoint", "Main menu"
    }
                                                                                                                                                                                                     : std::vector<std::string>{"New game", "Main menu"};
    // Lay out the choices vertically and highlight the currently selected index.
    for (std::size_t i = 0; i < choices.size(); ++i)
    {
        float y = 260 + i * 62.f;
        rect(440, y, 400, 49, static_cast<int>(i) == selected ? sf::Color(71, 65, 58) : sf::Color(29, 37, 49));
        centered(choices[i], y + 7, 24, static_cast<int>(i) == selected ? Gold : Pale);
    }
    // Display feedback, such as a failed save or missing checkpoint.
    if (messageTime > 0)
        centered(message, 600, 20, Gold);
    centered(
        "Up / Down   Enter select",
        670, 17, Mist
    );
}


// Build a keyboard/mouse-only settings screen. Its row order must match menuInput().
void Game::drawOptions() {

    rect(0, 0, Width, Height, Ink);

    label("SETTINGS", 55, 22, 38, Gold);

    // Show fixed navigation instructions; gameplay bindings below remain configurable.
    label(
        "Up / Down: select   Left / Right: change   "
        "Enter: bind/apply   Esc: back/cancel",
        55, 74, 18, Mist
    );

    // Mode names are indexed by settings.mode (0-2).
    const char* modes[] = {
        "Windowed",
        "Borderless (desktop size)",
        "Fullscreen"
    };

    // Retrieve the selected dimensions for display; borderless uses actual desktop size.
    auto res =
        Resolutions[static_cast<std::size_t>(
            settings.resolution
            )];

    // Each pair stores a row label and its current displayed value.
    std::vector<std::pair<std::string, std::string>> rows = {
        {
            "Resolution",
            std::to_string(res.x) + " x " +
            std::to_string(res.y)
        },
        {
            "Window mode",
            modes[settings.mode]
        }
    };

    // Append all 11 remappable action rows in Action enum order.
    for (int i = 0; i < ActionCount; ++i) {
        rows.emplace_back(
            ActionNames[i],
            keyName(settings.keys[i])
        );
    }

    // Append Apply and Back after the action rows.
    rows.emplace_back("Apply display settings", "Enter");
    rows.emplace_back("Back", "Enter");

    // Draw each row at a fixed vertical spacing.
    for (std::size_t i = 0; i < rows.size(); ++i) {
        float y = 112 + i * 31.f;

        // Compare the row index to the selection; highlight the selected row.
        bool active =
            static_cast<int>(i) == optionRow;

        rect(
            55, y, 1170, 29,
            active
            ? sf::Color(75, 65, 53)
            : sf::Color(23, 32, 44)
        );

        label(
            rows[i].first,
            72, y + 3, 18,
            active ? Gold : Pale
        );

        label(
            rows[i].second,
            695, y + 3, 18, Mist
        );
    }

    // During capture, draw a modal-style prompt above the settings rows.
    if (capture >= 0) {
        rect(
            200, 300, 880, 110,
            sf::Color(16, 22, 32)
        );

        centered(
            std::string("Press new key / mouse button for ")
            + ActionNames[capture],
            325, 22, Gold
        );

        centered("Esc cancels.", 360, 17, Mist);
    }

    // When not capturing, show temporary settings feedback instead.
    else if (messageTime > 0) {
        label(message, 55, 625, 18, Gold);
    }

    label(
        "Pause / menu navigation remain fixed.",
        55, 670, 16, Mist
    );
}

// Clear the back buffer, draw the screen selected by state, then present the frame.
void Game::draw()
{
    window.clear(Ink);
    // Reapply the fixed logical view before rendering.
    window.setView(view);
    if (state == State::Playing)
        drawLevel();
    else if (state == State::Options)
        drawOptions();
    else
        // Menu, Pause and Won all share drawMenu().
        drawMenu();
    // Present the completed frame to the window.
    window.display();
}


// The function responsible for initialisation and running the game.
int Game::run()
{
    // Initialise resources and persistent settings before entering the application loop.
    // Initialisation
    if (!loadFont())
    {
        std::cerr << "No usable system font found. Windows 11 Segoe UI or Arial is required.\n";
        return 1;
    }
    /**
     *The game loads previous settings,
     *checks whether saved progress exists and
     *creates the window using the player's settings.
     */
    // A failed load leaves the constructor defaults unchanged.
    settings.load(folder / "settings.txt");
    // Continue is available only if the checkpoint was loaded and validated.
    saveExists = checkpoint.load(folder / "save.txt");
    createWindow();
    // Measure real elapsed time between iterations using an SFML clock.
    sf::Clock frameClock;
    // Accumulate elapsed seconds until enough time exists for a fixed physics update.
    float accumulator = 0;
    while (window.isOpen())
    {
        const float raw = frameClock.restart().asSeconds();
        // Cap the simulation delta at 0.1 s to limit catch-up work after long delays.
        const float dt = std::min(raw, .1f);
        // Remember the previous state to avoid simulating elapsed menu time on entry to gameplay.
        const bool wasPlaying = state == State::Playing;

        // Process window events, sample physical input and handle menu commands.
        pollEvents();
        if (!window.isOpen())
            break;
        sampleInput();
        menuInput();

        // Menu actions can also close the window, so check again before drawing.
        if (!window.isOpen())
            break;
        // Simulate only if gameplay was active both before and after input processing.
        if (state == State::Playing && wasPlaying)
        {
            // At slow frame rates, execute multiple fixed updates; at fast rates, some frames may have none.
            accumulator += dt;
            // Fixed simulation updates; one-shot input is consumed on the first step only.
            while (accumulator >= Fixed && state == State::Playing)
            {
                // Copies the pending actions into the pressed array
                pressed = pending;
                // Clears the pending actions so that they cannot be executed repeatedly
                pending.fill(false);

                // Gameplay update uses the constant 1/60 s timestep.
                update(Fixed);
                accumulator -= Fixed;
            }
        }
        else
        {
            // Discard leftover simulation time and buffered actions while outside gameplay or entering it.
            accumulator = 0;
            pending.fill(false);
            // Keep interface message countdowns working in menus even when physics is paused.
            messageTime = std::max(0.f, messageTime - dt);
        }
        // Render once per loop iteration regardless of how many physics steps ran.
        draw();
    }
    // Save user preferences on normal exit; live mid-room gameplay is not saved here.
    settings.save(folder / "settings.txt");
    return 0;
}
