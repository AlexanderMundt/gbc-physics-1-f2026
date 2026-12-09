/*
Author:     Alexander Mundt 101632886
Class:      GAME2005
Professor:  Connor Smiley
Assignment: Lab Exercise 8
*/
#include "raylib.h"
#include "raymath.h"
#include "raygui.h"

#include <array>
#include <vector>
#include <cassert>

enum ColliderType
{
    COLLIDER_TYPE_NONE,
    COLLIDER_TYPE_CIRCLE,
    COLLIDER_TYPE_PLANE,
    COLLIDER_TYPE_BOX
};

struct Collider
{
    ColliderType type;
    union
    {
        struct
        {
            float radius;
        };
        struct
        {
            Vector2 normal;
        };
        struct
        {
            Vector2 halfExtents;
        };
    };
};

constexpr Vector2 GRAVITY = { 0.0f, 100.0f };

struct PhysicsBody
{
    Vector2 pos;
    Vector2 vel;
    Vector2 force;

    float gravity_scale;
    float mass_inverse;
    float drag;

    float coeff_friction;
    float coeff_restitution;

    Collider collider;
    bool collision;
    Color color;
};

struct HitPair
{
    PhysicsBody* a;
    PhysicsBody* b;
    Vector2 mtv;
};

inline bool BodyIsInfiniteMass(PhysicsBody body)
{
    bool inf = FloatEquals(body.mass_inverse, 0.0f);
    return inf;
}

inline float BodyMass(PhysicsBody body)
{
    float mass = FloatEquals(body.mass_inverse, 0.0f) ? 0.0f : 1.0f / body.mass_inverse;
    return mass;
}

inline Vector2 BodyAcc(PhysicsBody body)
{
    Vector2 acc = body.force * body.mass_inverse;
    return acc;
}

inline Vector2 Vector2Tangent(Vector2 v, Vector2 normal)
{
    float proj = Vector2DotProduct(v, normal);
    Vector2 tangent = v - normal * proj;
    return tangent;
}

// MTV resolves A from B
bool HitTestCircles(Vector2 pos_a, float radius_a, Vector2 pos_b, float radius_b, Vector2* mtv = nullptr)
{
    bool collision = CheckCollisionCircles(pos_a, radius_a, pos_b, radius_b);
    if (collision && mtv != nullptr)
    {
        Vector2 direction = Vector2Normalize(pos_a - pos_b);
        float magnitude = (radius_a + radius_b) - Vector2Distance(pos_a, pos_b);
        *mtv = direction * magnitude;
    }

    return collision;
}

// MTV resolves A (circle) from B (plane)
bool HitTestCirclePlane(Vector2 pos_circle, float radius, Vector2 pos_plane, Vector2 normal, Vector2* mtv = nullptr)
{
    Vector2 to_circle = pos_circle - pos_plane;
    float scalar_proj = Vector2DotProduct(to_circle, normal);
    bool collision = scalar_proj <= radius;

    if (collision && mtv != nullptr)
    {
        *mtv = normal * (radius - scalar_proj);
    }

    return collision;
}

//LE8
bool HitTestAABBs(Vector2 posA, Vector2 halfExtentsA, Vector2 posB, Vector2 halfExtentsB, Vector2* mtv = nullptr)
{
    float deltaX = posA.x - posB.x;
    float deltaY = posA.y - posB.y;

	//Use the absolute value of the delta because we only care about the magnitude
    float overlapX = (halfExtentsA.x + halfExtentsB.x) - fabsf(deltaX);
    float overlapY = (halfExtentsA.y + halfExtentsB.y) - fabsf(deltaY);

    if (overlapX <= 0.0f || overlapY <= 0.0f)
    {
        return false;
    }

    if (mtv)
    {
        //Move the box on the X
        if (overlapX < overlapY)
        {
            float direction = deltaX < 0 ? -1 : 1;
            *mtv = { overlapX * direction, 0 };
        }
        //Move the box on the Y
        else
        {
            float direction = deltaY < 0 ? -1 : 1;
            *mtv = { 0, overlapY * direction };
        }
    }

    return true;
}

//LE8
bool HitTestCircleAABB(Vector2 circlePos, float radius, Vector2 boxPos, Vector2 halfExtents, Vector2* mtv = nullptr)
{
    bool collision = false;

    float deltaX = fabsf(circlePos.x - boxPos.x);
    float deltaY = fabsf(circlePos.y - boxPos.y);

    //Collision
    if ((deltaX <= (halfExtents.x + radius)) && (deltaY <= (halfExtents.y + radius)))
    {
        if (deltaX <= halfExtents.x)
        {
            collision = true;
        }
        else if (deltaY <= halfExtents.y)
        {
            collision = true;
        }
        else
        {
            float cornerDistanceSq = (deltaX - halfExtents.x) * (deltaX - halfExtents.x) + (deltaY - halfExtents.y) * (deltaY - halfExtents.y);
            collision = (cornerDistanceSq <= (radius * radius));
        }
    }

    if (mtv)
    {
        //Closest point on the AABB to the circle's center
        float closestX = Clamp(circlePos.x, boxPos.x - halfExtents.x, boxPos.x + halfExtents.x);
        float closestY = Clamp(circlePos.y, boxPos.y - halfExtents.y, boxPos.y + halfExtents.y);

        Vector2 closestPoint = { closestX, closestY };
        Vector2 pointToCircle = circlePos - closestPoint;

        if (Vector2Length(pointToCircle) > 0.0f)
        {
            Vector2 direction = Vector2Normalize(pointToCircle);

            //Push the circle away from the box
            *mtv = direction * (radius - Vector2Length(pointToCircle));
        }
    }

    return collision;
}

void UpdateMotion(PhysicsBody* body, float dt)
{
    Vector2 acc = body->force * body->mass_inverse;
    acc += GRAVITY * body->gravity_scale;

    body->vel += acc * dt;
    body->vel *= powf(body->drag, dt);
    body->pos += body->vel * dt;

    body->force = Vector2Zeros;
}

void DrawBody(PhysicsBody body, Color color)
{
    const Collider& collider = body.collider;
    if (collider.type == COLLIDER_TYPE_CIRCLE)
    {
        DrawCircleV(body.pos, collider.radius, color);
    }
    if (collider.type == COLLIDER_TYPE_PLANE)
    {
        Vector2 perp = { collider.normal.y, -collider.normal.x };
        DrawLineEx(body.pos - perp * 1000.0f, body.pos + perp * 1000.0f, 4.0f, color);
        DrawLineEx(body.pos, body.pos + collider.normal * 50.0f, 2.0f, ORANGE);
    }
	if (collider.type == COLLIDER_TYPE_BOX)
	{
        Vector2 topLeft = body.pos - collider.halfExtents;
        Vector2 size = collider.halfExtents * 2.0f;

        //DrawRectangleV wants the top left corner
        DrawRectangleV(topLeft, size, color);
	}
}

std::vector<HitPair> DetectCollisions(const std::vector<PhysicsBody>& bodies)
{
    std::vector<HitPair> hits;
    for (size_t i = 0; i < bodies.size(); i++)
    {
        for (size_t j = i; j < bodies.size(); j++)
        {
            //This is needed to avoid checking a body against itself
            //which always resulted in a collision
            if (i == j) continue;

            const PhysicsBody* a = &bodies[i];
            const PhysicsBody* b = &bodies[j];

            if (BodyIsInfiniteMass(*a) && BodyIsInfiniteMass(*b)) continue;
            if (a->collider.type == COLLIDER_TYPE_PLANE && b->collider.type == COLLIDER_TYPE_PLANE) continue;

            bool collision = false;
            Vector2 mtv = Vector2Zeros;

            if (a->collider.type == COLLIDER_TYPE_CIRCLE && b->collider.type == COLLIDER_TYPE_CIRCLE)
            {
                collision = HitTestCircles(a->pos, a->collider.radius, b->pos, b->collider.radius, &mtv);
            }
            if (a->collider.type == COLLIDER_TYPE_CIRCLE && b->collider.type == COLLIDER_TYPE_PLANE)
            {
                collision = HitTestCirclePlane(a->pos, a->collider.radius, b->pos, b->collider.normal, &mtv);
            }
            if (a->collider.type == COLLIDER_TYPE_PLANE && b->collider.type == COLLIDER_TYPE_CIRCLE)
            {
                collision = HitTestCirclePlane(b->pos, b->collider.radius, a->pos, a->collider.normal, &mtv);
            }
            //---LE8---
            if (a->collider.type == COLLIDER_TYPE_BOX && b->collider.type == COLLIDER_TYPE_BOX)
            {
                collision = HitTestAABBs(a->pos, a->collider.halfExtents, b->pos, b->collider.halfExtents, &mtv);
            }
            if (a->collider.type == COLLIDER_TYPE_BOX && b->collider.type == COLLIDER_TYPE_CIRCLE)
            {
                collision = HitTestCircleAABB(b->pos, b->collider.radius, a->pos, a->collider.halfExtents, &mtv);
            }
            if (a->collider.type == COLLIDER_TYPE_CIRCLE && b->collider.type == COLLIDER_TYPE_BOX)
            {
                collision = HitTestCircleAABB(a->pos, a->collider.radius, b->pos, b->collider.halfExtents, &mtv);
            }

            if (collision)
            {
                // Swap A and B if A is static because B MUST be dynamic
                if (FloatEquals(a->mass_inverse, 0.0f))
                {
                    const PhysicsBody* temp = a;  // Store the static entity
                    a = b;                  // A is now the dynamic entity
                    b = temp;               // B is now the static entity
                }

                // Ensure mtv resolves A from B (points from B to A)
                if (Vector2DotProduct(a->pos - b->pos, mtv) < 0.0f)
                    mtv *= -1.0f;

                HitPair hit{};
                hit.a = (PhysicsBody*)a;
                hit.b = (PhysicsBody*)b;
                hit.mtv = mtv;
                hits.push_back(hit);
            }
        }
    }
    return hits;
}

void ResolveCollisions(std::vector<HitPair> hits)
{
    // Velocity resolution
    for (HitPair& hit : hits)
    {
        float invMass1 = hit.a->mass_inverse;
        float invMass2 = hit.b->mass_inverse;

        float invMassSum = invMass1 + invMass2;

        if (invMassSum == 0.0f)
        {
            continue;
        }

        Vector2 relativeVel = hit.a->vel - hit.b->vel;

        //Impluse direction
        Vector2 relativeNorm = Vector2Normalize(hit.mtv);

        //If objects are already separating don't apply an impulse
        if (Vector2DotProduct(relativeVel, relativeNorm) > 0.0f)
        {
            continue;
        }

        float coeffOfRestitution = fminf(hit.a->coeff_restitution, hit.b->coeff_restitution);

        float impulseMagnitude = -(1.0f + coeffOfRestitution) * Vector2DotProduct(relativeVel, relativeNorm) / invMassSum;

        Vector2 impulse = relativeNorm * impulseMagnitude;

        hit.a->vel += impulse * invMass1;
        hit.b->vel -= impulse * invMass2;
    }

    // DO NOT CHANGE ANY CODE BELOW HERE!
    {
        // Position resolution
        for (HitPair hit : hits)
        {
            if (BodyIsInfiniteMass(*hit.b))
            {
                // Apply full mtv to A if be is static
                hit.a->pos += hit.mtv;
            }
            else
            {
                // Apply 50% of mtv to A and 50% of mtv to B if both A and B are dynamic
                hit.a->pos += hit.mtv * 0.5f;
                hit.b->pos -= hit.mtv * 0.5f;
            }
        }
    }
}

class Scene
{
public:
    virtual void Load() {}
    virtual void Unload() {}

    virtual void Update(float dt) {}
    virtual void Draw() {}
};

////Inclass version
//enum SceneType : int
//{
//    SCENE_CIRCLES,
//    SCENE_CIRCLE_PLANE,
//    SCENE_BALL_PIT,
//    SCENE_FRICTION,
//    SCENE_IMPULSE,
//    //SCENE_AABB,       <-- Lab Exercise 8
//    SCENE_COUNT
//};

////LE7 version
//enum SceneType : int
//{
//    BOUNCY_BALL,
//    POOL_TABLE,
//    GALILEAN_CANNON,
//    SCENE_COUNT
//};

//LE8 version
enum SceneType : int
{
    AABB,
    SCENE_COUNT
};

class CircleTestScene : public Scene
{
public:
    void Load() final
    {
        circle1 = {};
        circle1.pos = { 400.0f, 400.0f };
        circle1.mass_inverse = 1.0f;
        circle1.drag = 1.0f;
        circle1.collider.type = COLLIDER_TYPE_CIRCLE;
        circle1.collider.radius = 20.0f;

        circle2 = {};
        circle2.pos = { 400.0f, 600.0f };
        circle2.mass_inverse = 1.0f;
        circle2.drag = 1.0f;
        circle2.collider.type = COLLIDER_TYPE_CIRCLE;
        circle2.collider.radius = 20.0f;
    }

    void Update(float dt) final
    {
        circle1.collision = circle2.collision = false;
        UpdateMotion(&circle1, dt);
        UpdateMotion(&circle2, dt);

        static bool use_mouse = true;
        if (IsKeyPressed(KEY_M)) use_mouse = !use_mouse;
        if (use_mouse) circle2.pos = GetMousePosition();

        Vector2 mtv = Vector2Zeros;
        bool collision = HitTestCircles(circle1.pos, circle1.collider.radius, circle2.pos, circle2.collider.radius, &mtv);
        circle1.pos += mtv;
        circle1.collision |= collision;
        circle2.collision |= collision;
    }

    void Draw() final
    {
        DrawBody(circle1, circle1.collision ? RED : GREEN);
        DrawBody(circle2, circle2.collision ? RED : GREEN);
        DrawProjCircles(circle1, circle2);
    }

private:
    PhysicsBody circle1;
    PhysicsBody circle2;

    void DrawProjCircles(PhysicsBody a, PhysicsBody b)
    {
        float len_ab = Vector2Length(b.pos - a.pos);
        Vector2 dir_ab = Vector2Normalize(b.pos - a.pos);
        DrawLineEx(a.pos, b.pos, 4.0f, PURPLE);
        DrawLineEx(a.pos, a.pos + dir_ab * a.collider.radius, 3.0f, BLUE);
        DrawLineEx(b.pos, b.pos - dir_ab * b.collider.radius, 3.0f, BLUE);
    }
};

class CirclePlaneTestScene : public Scene
{
public:
    void Load() final
    {
        Vector2 launch_force = Vector2UnitY * -10000.0f;

        circle_light = {};
        circle_light.pos = { 200.0f, 400.0f };
        circle_light.mass_inverse = 1.0f / 1.0f;
        circle_light.gravity_scale = 1.0f;
        circle_light.drag = 1.0f;
        circle_light.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_light.collider.radius = 20.0f;

        circle_medium = {};
        circle_medium.pos = { 400.0f, 400.0f };
        circle_medium.mass_inverse = 1.0f / 2.0f;
        circle_medium.gravity_scale = 1.0f;
        circle_medium.drag = 1.0f;
        circle_medium.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_medium.collider.radius = 20.0f;

        circle_heavy = {};
        circle_heavy.pos = { 600.0f, 400.0f };
        circle_heavy.mass_inverse = 1.0f / 5.0f;
        circle_heavy.gravity_scale = 1.0f;
        circle_heavy.drag = 1.0f;
        circle_heavy.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_heavy.collider.radius = 20.0f;

        circle_light.force += launch_force;
        circle_medium.force += launch_force;
        circle_heavy.force += launch_force;

        plane = {};
        plane.pos = { 400.0f, 600.0f };
        plane.collider.type = COLLIDER_TYPE_PLANE;
        plane.collider.normal = Vector2Rotate(Vector2UnitX, -75.0F * DEG2RAD);
    }

    void Update(float dt) final
    {
        circle_light.collision = circle_medium.collision = circle_heavy.collision = plane.collision = false;
        UpdateMotion(&circle_light, dt);
        UpdateMotion(&circle_medium, dt);
        UpdateMotion(&circle_heavy, dt);
        UpdateMotion(&plane, dt);

        if (IsKeyDown(KEY_E))
            plane.collider.normal = Vector2Rotate(plane.collider.normal, 100.0f * DEG2RAD * dt);
        if (IsKeyDown(KEY_Q))
            plane.collider.normal = Vector2Rotate(plane.collider.normal, -100.0f * DEG2RAD * dt);

        Vector2 mtv_light = Vector2Zeros;
        Vector2 mtv_medium = Vector2Zeros;
        Vector2 mtv_heavy = Vector2Zeros;
        bool collision_light = HitTestCirclePlane(circle_light.pos, circle_light.collider.radius, plane.pos, plane.collider.normal, &mtv_light);
        bool collision_medium = HitTestCirclePlane(circle_medium.pos, circle_medium.collider.radius, plane.pos, plane.collider.normal, &mtv_medium);
        bool collision_heavy = HitTestCirclePlane(circle_heavy.pos, circle_heavy.collider.radius, plane.pos, plane.collider.normal, &mtv_heavy);

        circle_light.pos += mtv_light;
        circle_medium.pos += mtv_medium;
        circle_heavy.pos += mtv_heavy;

        circle_light.collision |= collision_light;
        circle_medium.collision |= collision_medium;
        circle_heavy.collision |= collision_heavy;

        plane.collision |= collision_light || collision_medium || collision_heavy;
    }

    void Draw() final
    {
        DrawBody(circle_light, circle_light.collision ? RED : GREEN);
        DrawBody(circle_medium, circle_medium.collision ? RED : GREEN);
        DrawBody(circle_heavy, circle_heavy.collision ? RED : GREEN);
        DrawBody(plane, plane.collision ? RED : GREEN);
    }

private:
    PhysicsBody circle_light;
    PhysicsBody circle_medium;
    PhysicsBody circle_heavy;
    PhysicsBody plane;
};

class BallPitScene : public Scene
{
public:
    void Load() final
    {
        {
            PhysicsBody wall_left{};
            wall_left.pos = { 0.0f, 400.0f };
            wall_left.collider.type = COLLIDER_TYPE_PLANE;
            wall_left.collider.normal = Vector2UnitX;
            bodies.push_back(wall_left);
        }

        {
            PhysicsBody wall_right{};
            wall_right.pos = { 800.0f, 400.0f };
            wall_right.collider.type = COLLIDER_TYPE_PLANE;
            wall_right.collider.normal = Vector2UnitX * -1.0f;
            bodies.push_back(wall_right);
        }

        {
            PhysicsBody wall_top{};
            wall_top.pos = { 400.0f, 0.0f };
            wall_top.collider.type = COLLIDER_TYPE_PLANE;
            wall_top.collider.normal = Vector2UnitY;
            bodies.push_back(wall_top);
        }

        {
            PhysicsBody wall_bottom{};
            wall_bottom.pos = { 400.0f, 800.0f };
            wall_bottom.collider.type = COLLIDER_TYPE_PLANE;
            wall_bottom.collider.normal = Vector2UnitY * -1.0f;
            bodies.push_back(wall_bottom);
        }
    }

    void Unload() final
    {
        bodies.clear();
    }

    void Update(float dt) final
    {
        const float time_total = 0.5f;
        static float time = 0.0f;
        time += dt;
        if (time >= time_total)
        {
            time = 0.0f;

            PhysicsBody circle_light{};
            circle_light.pos = { 400.0f, 400.0f };
            circle_light.vel = Vector2Rotate(Vector2UnitY * -1.0f, GetRandomValue(-60, 60) * DEG2RAD) * 100.0f;
            circle_light.mass_inverse = 1.0f;
            circle_light.gravity_scale = 1.0f;
            circle_light.drag = 1.0f;
            circle_light.collider.type = COLLIDER_TYPE_CIRCLE;
            circle_light.collider.radius = 20.0f;
            circle_light.color.r = GetRandomValue(0, 255);
            circle_light.color.g = GetRandomValue(0, 255);
            circle_light.color.b = GetRandomValue(0, 255);
            circle_light.color.a = 255;
            bodies.push_back(circle_light);
        }

        for (PhysicsBody& body : bodies)
        {
            body.collision = false;
            UpdateMotion(&body, dt);
        }

        std::vector<HitPair> hits = DetectCollisions(bodies);
        ResolveCollisions(hits);

        // "Hack" to see velocity-resolution in action.
        // Filling in the "Velocity resolution" section for LE7 should remove the need for such hacks!
        for (HitPair hit : hits)
        {
            if (hit.b->collider.type == COLLIDER_TYPE_PLANE)
            {
                hit.a->vel = Vector2Reflect(hit.a->vel, Vector2Normalize(hit.mtv));
            }
            else
            {
                hit.a->vel *= -1.0f;
                hit.b->vel *= -1.0f;
            }
        }
    }

    void Draw() final
    {
        for (PhysicsBody& body : bodies)
        {
            DrawBody(body, body.color);
        }
    }

private:
    std::vector<PhysicsBody> bodies;
};

class FrictionScene : public Scene
{
public:
    void Load() final
    {
        plane = {};
        plane.pos = { 400.0f, 600.0f };
        plane.collider.type = COLLIDER_TYPE_PLANE;
        plane.collider.normal = Vector2Rotate(Vector2UnitX, -75.0F * DEG2RAD);

        Vector2 launch_force = Vector2UnitY * -10000.0f;

        //Circle 1 light sticky
        circle_light_sticky = {};
        circle_light_sticky.pos = { 100.0f, 400.0f };

        circle_light_sticky.mass_inverse = 1.0f / 2.0f;
        circle_light_sticky.coeff_friction = 0.1f;

        circle_light_sticky.gravity_scale = 1.0f;
        circle_light_sticky.drag = 1.0f;

        circle_light_sticky.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_light_sticky.collider.radius = 20.0f;

        circle_light_sticky.force += launch_force;

        //Circle 2 light grippy
        circle_light_grippy = {};
        circle_light_grippy.pos = { 200.0f, 400.0f };

        circle_light_grippy.mass_inverse = 1.0f / 2.0f;
        circle_light_grippy.coeff_friction = 0.8f;

        circle_light_grippy.gravity_scale = 1.0f;
        circle_light_grippy.drag = 1.0f;

        circle_light_grippy.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_light_grippy.collider.radius = 20.0f;

        circle_light_grippy.force += launch_force;

        //Circle 3 heavy sticky
        circle_heavy_sticky = {};
        circle_heavy_sticky.pos = { 300.0f, 400.0f };

        circle_heavy_sticky.mass_inverse = 1.0f / 8.0f;
        circle_heavy_sticky.coeff_friction = 0.1f;

        circle_heavy_sticky.gravity_scale = 1.0f;
        circle_heavy_sticky.drag = 1.0f;

        circle_heavy_sticky.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_heavy_sticky.collider.radius = 20.0f;

        circle_heavy_sticky.force += launch_force;

        //Circle 4 heavy grippy
        circle_heavy_grippy = {};
        circle_heavy_grippy.pos = { 400.0f, 400.0f };

        circle_heavy_grippy.mass_inverse = 1.0f / 8.0f;
        circle_heavy_grippy.coeff_friction = 0.8f;

        circle_heavy_grippy.gravity_scale = 1.0f;
        circle_heavy_grippy.drag = 1.0f;

        circle_heavy_grippy.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_heavy_grippy.collider.radius = 20.0f;

        circle_heavy_grippy.force += launch_force;
    }

    void Update(float dt) final
    {
        if (IsKeyDown(KEY_E))
            plane.collider.normal = Vector2Rotate(plane.collider.normal, 100.0f * DEG2RAD * dt);
        if (IsKeyDown(KEY_Q))
            plane.collider.normal = Vector2Rotate(plane.collider.normal, -100.0f * DEG2RAD * dt);

        //Circle 1 light sticky
        Vector2 mtv = Vector2Zeros;
        circle_light_sticky.collision = HitTestCirclePlane(circle_light_sticky.pos, circle_light_sticky.collider.radius, plane.pos, plane.collider.normal, &mtv);
        Vector2 fNet = Vector2Zeros;
        if (circle_light_sticky.collision)
        {
            fNet = CalculateFriction(circle_light_sticky, plane);
        }
        circle_light_sticky.pos += mtv;
        circle_light_sticky.force += fNet;

        //Circle 2 light grippy
        mtv = Vector2Zeros;
        circle_light_grippy.collision = HitTestCirclePlane(circle_light_grippy.pos, circle_light_grippy.collider.radius, plane.pos, plane.collider.normal, &mtv);
        fNet = Vector2Zeros;
        if (circle_light_grippy.collision)
        {
            fNet = CalculateFriction(circle_light_grippy, plane);
        }
        circle_light_grippy.pos += mtv;
        circle_light_grippy.force += fNet;

        //Circle 3 heavy sticky
        mtv = Vector2Zeros;
        circle_heavy_sticky.collision = HitTestCirclePlane(circle_heavy_sticky.pos, circle_heavy_sticky.collider.radius, plane.pos, plane.collider.normal, &mtv);
        fNet = Vector2Zeros;
        if (circle_heavy_sticky.collision)
        {
            fNet = CalculateFriction(circle_heavy_sticky, plane);
        }
        circle_heavy_sticky.pos += mtv;
        circle_heavy_sticky.force += fNet;

        //Circle 3 heavy sticky
        mtv = Vector2Zeros;
        circle_heavy_grippy.collision = HitTestCirclePlane(circle_heavy_grippy.pos, circle_heavy_grippy.collider.radius, plane.pos, plane.collider.normal, &mtv);
        fNet = Vector2Zeros;
        if (circle_heavy_grippy.collision)
        {
            fNet = CalculateFriction(circle_heavy_grippy, plane);
        }
        circle_heavy_grippy.pos += mtv;
        circle_heavy_grippy.force += fNet;

        UpdateMotion(&circle_light_sticky, dt);
        UpdateMotion(&circle_light_grippy, dt);
        UpdateMotion(&circle_heavy_sticky, dt);
        UpdateMotion(&circle_heavy_grippy, dt);
    }

    void Draw() final
    {
        DrawBody(plane, LIGHTGRAY);

        DrawBody(circle_light_sticky, RED);
        DrawBody(circle_light_grippy, GREEN);
        DrawBody(circle_heavy_sticky, BLUE);
        DrawBody(circle_heavy_grippy, YELLOW);

        DrawForces(circle_light_sticky, plane);
        DrawForces(circle_light_grippy, plane);
        DrawForces(circle_heavy_sticky, plane);
        DrawForces(circle_heavy_grippy, plane);
    }

private:

    // LE6 TODO -- setup the remaining 3 circles accordingly and add them to the simulation!
    PhysicsBody circle_light_sticky;
    PhysicsBody circle_light_grippy;
    PhysicsBody circle_heavy_sticky;
    PhysicsBody circle_heavy_grippy;
    PhysicsBody plane;

    // LE6
    void DrawForces(PhysicsBody circle, PhysicsBody plane)
    {
        Vector2 fg = GRAVITY / circle.mass_inverse;
        Vector2 fn = plane.collider.normal * Vector2Length(fg);
        Vector2 ff = Vector2Tangent(circle.vel * -circle.coeff_friction, plane.collider.normal);

        DrawLineEx(circle.pos, circle.pos + fn, 4.0f, GREEN);
        DrawLineEx(circle.pos, circle.pos + ff, 4.0f, ORANGE);
        DrawLineEx(circle.pos, circle.pos + fg, 4.0f, PURPLE);
        DrawLineEx(circle.pos, circle.pos + circle.vel * 0.5, 4.0f, RED);
    }

    Vector2 CalculateFriction(PhysicsBody circle, PhysicsBody plane)
    {
        Vector2 fg = GRAVITY / circle.mass_inverse;
        Vector2 fn = plane.collider.normal * Vector2Length(fg);
        Vector2 ff = Vector2Tangent(circle.vel * -circle.coeff_friction, plane.collider.normal);

        //We are already applying the force of gravity elsewhere so just add the remaining two factors in
        return fn + ff;
    }
};

//LE7 1
class BouncyBallScene : public Scene
{
public:
    void Load() final
    {
        {
            PhysicsBody ground{};
            ground.pos = { 400.0f, 600.0f };
            ground.collider.type = COLLIDER_TYPE_PLANE;
            ground.collider.normal = Vector2UnitY * -1.0f;
            ground.coeff_restitution = 1.0f;
            ground.color = BLUE;
            bodies.push_back(ground);
        }

        // LE7 TODO #1
        // TODO -- add bouncy ball vs pool balls vs Galilean Cannon configurations here
        // Consider making 3 separate initialization functions then reloading your scene accordingly to switch configurations
        // Alternatively, you may make 3 separate scenes, do whatever's easiest to you!

        PhysicsBody bouncyBall{};
        bouncyBall.pos = { 400.0f, 200.0f };
        bouncyBall.collider.type = COLLIDER_TYPE_CIRCLE;
        bouncyBall.collider.radius = 20.0f;

        bouncyBall.mass_inverse = 1.0f / 1.0f;
        bouncyBall.gravity_scale = 1.0f;
        bouncyBall.drag = 1.0f;
        bouncyBall.coeff_restitution = 0.75f;

        bouncyBall.color = ORANGE;

        bodies.push_back(bouncyBall);
    }

    void Unload() final
    {
        bodies.clear();
    }

    void Update(float dt) final
    {
        for (PhysicsBody& body : bodies)
        {
            body.collision = false;
            UpdateMotion(&body, dt);
        }

        // LE7 TODO #2 Fill in the resolve velocity section within ResolveCollisions
        // If done correctly, the 3 scenarious in #1 should behave as shown in the LE7 videos!
        std::vector<HitPair> hits = DetectCollisions(bodies);

        // Color based on collision status, otherwise DrawBody will render your body as BLANK (invisible) unless you've explicitly specified said body's color
        for (HitPair hit : hits)
            hit.a->collision = hit.b->collision = true;
        //for (PhysicsBody& body : bodies)
        //    body.color = body.collision ? RED : body.color;

        ResolveCollisions(hits);
    }

    void Draw() final
    {
        for (PhysicsBody& body : bodies)
        {
            DrawBody(body, body.collision ? RED : body.color);
        }

        //PhysicsBody* bouncyBall = &bodies.back();

        //DrawText(TextFormat("Ball Inverse Mass %.1f", bouncyBall->mass_inverse), 32.0f, 30.0f, 16, DARKGRAY);
        //GuiSlider(Rectangle{ 20.0f, 50.0f, 160.0f, 40.0f }, "0.1", "1", &bouncyBall->mass_inverse, 0.1f, 1.0f);
    }

private:
    std::vector<PhysicsBody> bodies;
};

//LE7 2
class PoolTableScene : public Scene
{
public:
    void Load() final
    {
        {
            PhysicsBody table{};
            table.pos = { 400.0f, 600.0f };
            table.collider.type = COLLIDER_TYPE_PLANE;
            table.collider.normal = Vector2UnitY * -1.0f;
            table.coeff_restitution = 0.0f; //Table should not bounce the balls in this scene
            table.color = GREEN;
            bodies.push_back(table);
        }

        //Ball1
        PhysicsBody purpleBall{};
        purpleBall.pos = { 50.0f, 580.0f };
        purpleBall.collider.type = COLLIDER_TYPE_CIRCLE;
        purpleBall.collider.radius = 20.0f;

        purpleBall.mass_inverse = purpleBallInverseMass;
        purpleBall.gravity_scale = 1.0f;
        purpleBall.drag = 1.0f;
        purpleBall.coeff_restitution = 0.75f;

        purpleBall.color = PURPLE;

        //Pool cue hit force
        purpleBall.force += Vector2UnitX * purpleBallInitialVelocityX;

        bodies.push_back(purpleBall);

        //Ball2
        PhysicsBody orangeBall{};
        orangeBall.pos = { 500.0f, 580.0f };
        orangeBall.collider.type = COLLIDER_TYPE_CIRCLE;
        orangeBall.collider.radius = 20.0f;

        orangeBall.mass_inverse = orangeBallInverseMass;
        orangeBall.gravity_scale = 1.0f;
        orangeBall.drag = 1.0f;
        orangeBall.coeff_restitution = 0.75f;

        orangeBall.color = ORANGE;

        bodies.push_back(orangeBall);
    }

    void Unload() final
    {
        bodies.clear();
    }

    void Update(float dt) final
    {
        for (PhysicsBody& body : bodies)
        {
            body.collision = false;
            UpdateMotion(&body, dt);
        }

        std::vector<HitPair> hits = DetectCollisions(bodies);

        for (HitPair hit : hits)
            hit.a->collision = hit.b->collision = true;

        ResolveCollisions(hits);
    }

    void Draw() final
    {
        for (PhysicsBody& body : bodies)
        {
            DrawBody(body, body.color);
        }

        PhysicsBody* purpleBall = &bodies[1];

        DrawText(TextFormat("Purple Ball Inverse Mass (lower is heavier): %.1f", purpleBallInverseMass), 25.0f, 30.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 20.0f, 50.0f, 270.0f, 40.0f }, "0.1", "1", &purpleBallInverseMass, 0.1f, 1.0f);
        DrawText(TextFormat("Purple Ball Inverse Mass (current): %.1f", purpleBall->mass_inverse), 32.0f, 95.0f, 16, DARKGRAY);

        DrawText(TextFormat("Purple Ball Initial Velocity: %.1f", purpleBallInitialVelocityX), 425.0f, 30.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 420.0f, 50.0f, 270.0f, 40.0f }, "1", "50000", &purpleBallInitialVelocityX, 1.0f, 50000.0f);
        DrawText("Reload (R) to update velocity", 425.0f, 95.0f, 16, DARKGRAY);

        PhysicsBody* orangeBall = &bodies[2];

        DrawText(TextFormat("Orange Ball Inverse Mass (lower is heavier): %.1f", orangeBallInverseMass), 25.0f, 130.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 20.0f, 150.0f, 270.0f, 40.0f }, "0.1", "1", &orangeBallInverseMass, 0.1f, 1.0f);
        DrawText(TextFormat("Orange Ball Inverse Mass (current): %.1f", orangeBall->mass_inverse), 25.0f, 195.0f, 16, DARKGRAY);

    }

private:
    std::vector<PhysicsBody> bodies;
    float purpleBallInverseMass = 1.0f / 1.0f;
    float purpleBallInitialVelocityX = 10000.0f;
    float orangeBallInverseMass = 1.0f / 1.0f;
};

//LE7 3
class GalileanCannonScene : public Scene
{
public:
    void Load() final
    {
        {
            PhysicsBody ground{};
            ground.pos = { 400.0f, 600.0f };
            ground.collider.type = COLLIDER_TYPE_PLANE;
            ground.collider.normal = Vector2UnitY * -1.0f;
            ground.coeff_restitution = 1.0f;
            ground.color = GRAY;
            bodies.push_back(ground);
        }

        //Ball1
        PhysicsBody purpleBall{};
        purpleBall.pos = { 400.0f, 180.0f };
        purpleBall.collider.type = COLLIDER_TYPE_CIRCLE;
        purpleBall.collider.radius = 20.0f;

        purpleBall.mass_inverse = purpleBallInverseMass;
        purpleBall.gravity_scale = 1.0f;
        purpleBall.drag = 1.0f;
        purpleBall.coeff_restitution = 0.75f;

        purpleBall.color = PURPLE;

        bodies.push_back(purpleBall);

        //Ball2
        PhysicsBody orangeBall{};
        orangeBall.pos = { 400.0f, 200.0f };
        orangeBall.collider.type = COLLIDER_TYPE_CIRCLE;
        orangeBall.collider.radius = 20.0f;

        orangeBall.mass_inverse = orangeBallInverseMass;
        orangeBall.gravity_scale = 1.0f;
        orangeBall.drag = 1.0f;
        orangeBall.coeff_restitution = 0.75f;

        orangeBall.color = ORANGE;

        bodies.push_back(orangeBall);
    }

    void Unload() final
    {
        bodies.clear();
    }

    void Update(float dt) final
    {
        for (PhysicsBody& body : bodies)
        {
            body.collision = false;
            UpdateMotion(&body, dt);
        }

        std::vector<HitPair> hits = DetectCollisions(bodies);

        for (HitPair hit : hits)
            hit.a->collision = hit.b->collision = true;

        ResolveCollisions(hits);
    }

    void Draw() final
    {
        for (PhysicsBody& body : bodies)
        {
            DrawBody(body, body.color);
        }

        PhysicsBody* purpleBall = &bodies[1];

        DrawText(TextFormat("Purple Ball Inverse Mass (lower is heavier): %.1f", purpleBallInverseMass), 25.0f, 30.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 20.0f, 50.0f, 270.0f, 40.0f }, "0.1", "1", &purpleBallInverseMass, 0.1f, 1.0f);
        DrawText(TextFormat("Purple Ball Inverse Mass (current): %.1f", purpleBall->mass_inverse), 25.0f, 95.0f, 16, DARKGRAY);

        PhysicsBody* orangeBall = &bodies[2];

        DrawText(TextFormat("Orange Ball Inverse Mass (lower is heavier): %.1f", orangeBallInverseMass), 25.0f, 130.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 20.0f, 150.0f, 270.0f, 40.0f }, "0.1", "1", &orangeBallInverseMass, 0.1f, 1.0f);
        DrawText(TextFormat("Orange Ball Inverse Mass (current): %.1f", orangeBall->mass_inverse), 25.0f, 195.0f, 16, DARKGRAY);
    }

private:
    std::vector<PhysicsBody> bodies;
    float purpleBallInverseMass = 1.0f / 1.0f;
    float orangeBallInverseMass = 1.0f / 2.0f;
};

//LE8
class AABBTestScene : public Scene
{
public:
    void Load() final
    {
        PhysicsBody base{};
		base.pos = { 400.0f, 600.0f };
        base.mass_inverse = 0.0f;
        base.gravity_scale = 0.0f;
        base.drag = 1.0f;
        base.coeff_restitution = 0.0f;
        base.coeff_friction = 1.0f;

		base.collider.type = COLLIDER_TYPE_BOX;
		base.collider.halfExtents = { 300.0f, 30.0f };

		base.color = BLUE;

        bodies.push_back(base);

        //--Tower--
        float boxInstantiationHeight = 400.0f;

		for (int i = 1; i <= 2; i++, boxInstantiationHeight -= 100.0f)
		{
			PhysicsBody box{};
			box.pos = { 500.0f, boxInstantiationHeight };
			box.mass_inverse = 1.0f / 6.0f;
			box.gravity_scale = 1.0f;
			box.drag = 1.0f;
			box.coeff_restitution = 0.2f;

			box.collider.type = COLLIDER_TYPE_BOX;
			box.collider.halfExtents = { 30.0f, 30.0f };

			box.color = GREEN;
			bodies.push_back(box);
		}

		for (int i = 1; i <= 2; i++, boxInstantiationHeight -= 100.0f)
		{
			PhysicsBody box{};
			box.pos = { 500.0f, boxInstantiationHeight };
			box.mass_inverse = 1.0f / 3.0f;
			box.gravity_scale = 1.0f;
			box.drag = 1.0f;
			box.coeff_restitution = 0.2f;

			box.collider.type = COLLIDER_TYPE_BOX;
			box.collider.halfExtents = { 20.0f, 30.0f };

			box.color = RED;
			bodies.push_back(box);
		}

		for (int i = 1; i <= 2; i++, boxInstantiationHeight -= 100.0f)
		{
			PhysicsBody box{};
			box.pos = { 500.0f, boxInstantiationHeight };
			box.mass_inverse = 1.0f / 1.0f;
			box.gravity_scale = 1.0f;
			box.drag = 1.0f;
			box.coeff_restitution = 0.2f;

			box.collider.type = COLLIDER_TYPE_BOX;
			box.collider.halfExtents = { 10.0f, 30.0f };

			box.color = PURPLE;
			bodies.push_back(box);
		}
		//--Tower End--
    }

    void Unload() final
    {
        bodies.clear();
    }

    void Update(float dt) final
    {
        for (PhysicsBody& body : bodies)
        {
            body.collision = false;
            UpdateMotion(&body, dt);
        }

        std::vector<HitPair> hits = DetectCollisions(bodies);

        for (HitPair hit : hits)
            hit.a->collision = hit.b->collision = true;

        ResolveCollisions(hits);
    }

    void Draw() final
    {
        launchDir = Vector2Rotate(Vector2UnitX, -launchAng * DEG2RAD);
        launchForce = launchDir * launchSpd;

        if (IsKeyPressed(KEY_SPACE))
        {
            PhysicsBody ball{};
            ball.pos = launchPos;
            ball.mass_inverse = 1.0f / 1.0f;
            ball.gravity_scale = 1.0f;
            ball.drag = 1.0f;
            ball.coeff_restitution = 1.0f;

            ball.collider.type = COLLIDER_TYPE_CIRCLE;
			ball.collider.radius = 20.0f;

            ball.force += launchForce;

            ball.color = ORANGE;

            bodies.push_back(ball);
        }

        for (PhysicsBody& body : bodies)
        {
            DrawBody(body, body.color);
        }

        //GUI
        DrawText(TextFormat("Launch Angle %.1f", launchAng), 32.0f, 30.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 20.0f, 50.0f, 160.0f, 40.0f }, "0", "90", &launchAng, 0.0f, 90.0f);

        DrawText(TextFormat("Launch Speed %.1f", launchSpd), 32.0f, 100.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 20.0f, 120.0f, 160.0f, 40.0f }, "5000", "20000", &launchSpd, 5000.0f, 20000.0f);

        DrawText(TextFormat("Launch PosX %.0f", launchPos.x), 252.0f, 30.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 240.0f, 50.0f, 160.0f, 40.0f }, "0", "800", &launchPos.x, 0.0f, 800.0f);

        DrawText(TextFormat("Launch PosY %.0f", launchPos.y), 252.0f, 100.0f, 16, DARKGRAY);
        GuiSlider(Rectangle{ 240.0f, 120.0f, 160.0f, 40.0f }, "0", "800", &launchPos.y, 0.0f, 800.0f);

        DrawLineEx(launchPos, launchPos + launchForce, 5.0f, ORANGE);
    }

private:
    std::vector<PhysicsBody> bodies;

    float launchAng = 10.0f;
    float launchSpd = 12000.0f;
    Vector2 launchPos = { 100.0f, 550.0f };
    Vector2 launchDir = Vector2Rotate(Vector2UnitX, -launchAng * DEG2RAD);
    Vector2 launchForce = launchDir * launchSpd;

};

int main()
{
    InitWindow(800, 800, "Physics-1");
    InitAudioDevice();
    SetTargetFPS(60);

    const char* scene_names[SCENE_COUNT];
	scene_names[AABB] = "AABB Test";
    //scene_names[BOUNCY_BALL] = "Bouncy Ball Test";
    //scene_names[POOL_TABLE] = "Pool Table Test";
    //scene_names[GALILEAN_CANNON] = "Galilean Cannon Test";
    //scene_names[SCENE_CIRCLES] = "Circle-Circle Test";
    //scene_names[SCENE_CIRCLE_PLANE] = "Circle-Plane Test";
    //scene_names[SCENE_BALL_PIT] = "Ball Pit";
    //scene_names[SCENE_FRICTION] = "Friction Test (LE6)";
    //scene_names[SCENE_IMPULSE] = "Impulse Test (LE7)";

    Scene* scenes[SCENE_COUNT];
	scenes[AABB] = new AABBTestScene;
    //scenes[BOUNCY_BALL] = new BouncyBallScene;
    //scenes[POOL_TABLE] = new PoolTableScene;
    //scenes[GALILEAN_CANNON] = new GalileanCannonScene;
    //scenes[SCENE_CIRCLES] = new CircleTestScene;
    //scenes[SCENE_CIRCLE_PLANE] = new CirclePlaneTestScene;
    //scenes[SCENE_BALL_PIT] = new BallPitScene;
    //scenes[SCENE_FRICTION] = new FrictionScene;
    //scenes[SCENE_IMPULSE] = new ImpulseScene;

    int scene_index = 0;
    scenes[scene_index]->Load();
    SetWindowTitle(scene_names[scene_index]);

    int frame_count = 0;
    while (!WindowShouldClose())
    {
        if (IsKeyPressed(KEY_TAB))
        {
            scenes[scene_index]->Unload();
            ++scene_index %= SCENE_COUNT;
            scenes[scene_index]->Load();
            SetWindowTitle(scene_names[scene_index]);
        }

        if (IsKeyPressed(KEY_R))
        {
            scenes[scene_index]->Unload();
            scenes[scene_index]->Load();
        }

        // GetFrameTime() is unstable on frames 0 and 1
        if (frame_count >= 2)
        {
            float dt = GetFrameTime();
            scenes[scene_index]->Update(dt);
        }

        BeginDrawing();
        ClearBackground(WHITE);
        DrawFPS(720, 10);
        scenes[scene_index]->Draw();
        EndDrawing();

        frame_count++;
    }

    scenes[scene_index]->Unload();
    for (int i = 0; i < SCENE_COUNT; i++)
        delete scenes[i];

    CloseAudioDevice();
    CloseWindow();
    return 0;
}