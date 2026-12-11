#include "Physics.hpp"

/**
 * Manages the Box2D physics world
 */

// Constructor: initialise the owned world.
Physics::Physics() { reset(); }
// Destructor
Physics::~Physics()
{
    // Check the ID before destruction so the null handle is never destroyed.
    if (b2World_IsValid(world))
        b2DestroyWorld(world);
}

// Reset room physics; destruction also removes bodies, shapes and contacts owned by the old world.
void Physics::reset()
{
    if (b2World_IsValid(world))
        b2DestroyWorld(world);
    // Start from Box2D default world settings before overriding gravity.
    auto def = b2DefaultWorldDef();
    // Gravity is acceleration in m/s^2: zero horizontally, +20 vertically (positive Y is down).
    def.gravity = {0.f, 20.f};
	// Create a new Box2D world with the specified definition.
    // Pass the address of the definition; Box2D returns a handle to the new world.
    world = b2CreateWorld(&def);
}
// One outer step uses four solver substeps to improve physical accuracy.
void Physics::step(float dt) { b2World_Step(world, dt, 4); }

// Reusable function that creates rectangular physical objects.
b2BodyId Physics::box(float x, float y, float w, float h, bool dynamic,
                      uint64_t category, uint64_t mask)
{
    // Obtain a default body definition, not a world definition.
    auto bodyDef = b2DefaultBodyDef();
    // Body origin is its centre; the caller supplies world coordinates.
    bodyDef.position = {x, y};
	// Sets types of bodies to dynamic (responds to gravity and collisions) or static (Does not move under gravity or forces)
    bodyDef.type = dynamic ? b2_dynamicBody : b2_staticBody;
    // Disable rotation
    bodyDef.fixedRotation = true;
    // Dynamic character bodies cannot sleep; the flag is enabled for static bodies (which do not move).
    bodyDef.enableSleep = !dynamic;
    // Create the body in this wrapper's world and retain its ID.
    auto body = b2CreateBody(world, &bodyDef);
    // Shape definition holds collision filters and material properties separately from the body.
    auto shapeDef = b2DefaultShapeDef();

    //For two shapes to collide under these category / mask rules, both must accept the other's category
    // Describes what the object is.
    shapeDef.filter.categoryBits = category;
    // Describes which categories the object accepts for collisions.
    shapeDef.filter.maskBits = mask;


    // Zero friction removes tangential contact resistance; horizontal stopping is controlled by gameplay velocity.
    shapeDef.material.friction = 0.f;
	// Set density to 1 kg/m² for dynamic bodies and 0 for static bodies
    shapeDef.density = dynamic ? 1.f : 0.f;

	// Create a polygon shape with the specified width and height (box2d expect half dimensions)
    // b2MakeBox takes half-extents; w and h are full dimensions.
    auto polygon = b2MakeBox(w * .5f, h * .5f);
    // Attaches the rectangular collision shape to the physical body
    b2CreatePolygonShape(body, &shapeDef, &polygon);
    // Return the handle, not a pointer to a local definition.
    return body;
}

// Check if a body is "grounded" (in contact with the ground)
bool Physics::grounded(b2BodyId body) const
{
    // Creates an array of 16 contact records
    b2ContactData contacts[16];
    // Retrieve information of collisions with other objects
    // Retrieve at most 16 contact records; suitable for the simple rectangular characters.
    const int n = b2Body_GetContactData(body, contacts, 16);

	// Iterate through the contact records to check if any of them indicate that the body is grounded.
    for (int i = 0; i < n; ++i)
    {
        // Read-only reference to the current contact record
        const auto &c = contacts[i];

        // A contact normal points from shape A to shape B.  
        // However, our player could be either shape A or shape B.
        // If the player is shape A, we leave the normal unchanged.
        // If the player is shape B, we reverse its direction.
        const bool isA = B2_ID_EQUALS(b2Shape_GetBody(c.shapeIdA), body);
        // Orient the contact normal from the queried body towards the other shape.
        const float ny = c.manifold.normal.y * (isA ? 1.f : -1.f);

        // Inspect each contact point in the manifold.
        for (int p = 0; p < c.manifold.pointCount; ++p)
            // ny > 0.55 accepts downward support normals (up to about 56.6 degrees from vertical).
            // A horizontal floor has ny near 1; a vertical wall has ny near 0.
            // A ceiling contact points upwards and fails the positive-Y test.
            // Separation is the signed distance between contact points along the normal.
            // Accept penetration or a small positive gap (<0.035 m), including speculative contacts.
            if (ny > .55f && c.manifold.points[p].separation < .035f)
                // Any suitable support contact is sufficient for grounding.
                return true;
    }
    // No qualifying support contact was found.
    return false;
}
