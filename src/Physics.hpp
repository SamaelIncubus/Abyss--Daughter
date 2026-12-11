// Prevent this header from being included more than once in a translation unit.
#pragma once

//Library
// Box2D library
#include <box2d/box2d.h>
// Standard library header
// Fixed-width integer types for the collision bitmasks.
#include <cstdint>

// Responsible for managing the physics world and its objects.
// RAII wrapper: constructor creates the world, destructor releases it.
class Physics
{
public:
	// Collision categories for different types of objects in the physics world
    // Represent individual binary bits 1 (0001), 2 (0010), 4 (0100), 8 (1000)
    // Combine independent categories using bitwise OR: 1 | 2 = 3 (0011).
    static constexpr uint64_t Terrain = 1, Bars = 2, Lyudy = 4, Shasa = 8;

    // Creates the physics world
    Physics();
    // Destroys the physics world
    ~Physics();

    // Disables the copy constructor
    // Prevent two Physics wrappers from owning the same world ID and destroying it twice.
    Physics(const Physics &) = delete;
    // Disables copy assignment
    Physics &operator=(const Physics &) = delete;

    // Destroy the existing world and recreate it; all previous body IDs become invalid.
    void reset();

    // Advance the world by dt seconds using four internal solver substeps.
    void step(float dt);

    // Create a rectangular body at centre (x,y), with full width and height in metres.
    b2BodyId box(float x, float y, float w, float h, bool dynamic,
                 // By default the body is Terrain and its mask accepts all category bits.
                 uint64_t category = Terrain, uint64_t mask = UINT64_MAX);
    // Detects whether a body is supported by the ground
    // Read-only query of support contacts; does not modify the wrapper.
    bool grounded(b2BodyId body) const;

private:
    // Opaque Box2D world handle; the null ID represents no world.
    b2WorldId world = b2_nullWorldId;
};
