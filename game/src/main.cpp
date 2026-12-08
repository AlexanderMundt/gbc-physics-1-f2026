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
    COLLIDER_TYPE_PLANE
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
    };
};

constexpr Vector2 GRAVITY = { 0.0f, 100.0f };


struct PhysicsBody;
struct PhysicsWorld;
using CollisionCallback = void(*)(PhysicsBody* self, PhysicsBody* other, Vector2 mtv, PhysicsWorld& world);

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
    CollisionCallback on_collision;

    bool collision;
    Color color;
};

struct PhysicsWorld
{
    std::vector<PhysicsBody> entities;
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
}

std::vector<HitPair> DetectCollisions(const std::vector<PhysicsBody>& bodies)
{
    std::vector<HitPair> hits;
    for (size_t i = 0; i < bodies.size(); i++)
    {
        for (size_t j = i + 1; j < bodies.size(); j++)
        {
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
    for (HitPair hit : hits)
    {
        // Follow the formula on line 174 to the end of the file to complete this section using friction and impulse:
        // https://github.com/gszauer/GamePhysicsCookbook/blob/master/Code/RigidbodyVolume.cpp#L174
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

void DispatchCollisionCallbacks(std::vector<HitPair> hits, PhysicsWorld& world)
{
    for (HitPair hit : hits)
    {
        if (hit.a->on_collision != nullptr)
            hit.a->on_collision(hit.a, hit.b, hit.mtv, world);

        if (hit.b->on_collision != nullptr)
            hit.b->on_collision(hit.b, hit.a, hit.mtv, world);
    }
}

void OnBallCollision(PhysicsBody* self, PhysicsBody* other, Vector2 mtv, PhysicsWorld& world)
{
    self->color.r = GetRandomValue(0, 255);
    self->color.g = GetRandomValue(0, 255);
    self->color.b = GetRandomValue(0, 255);
    self->color.a = 255;

    // Hack to change motion prior to Lab 7
    {
        if (other->collider.type == COLLIDER_TYPE_PLANE)
        {
            self->vel = Vector2Reflect(self->vel, Vector2Normalize(mtv));
        }
        else
        {
            self->vel *= -1.0f;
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

enum SceneType : int
{
    SCENE_CIRCLES,
    SCENE_CIRCLE_PLANE,
    SCENE_BALL_PIT,
    SCENE_FRICTION,
    SCENE_IMPULSE,
    //SCENE_AABB,       <-- Lab Exercise 8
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
            world.entities.push_back(wall_left);
        }

        {
            PhysicsBody wall_right{};
            wall_right.pos = { 800.0f, 400.0f };
            wall_right.collider.type = COLLIDER_TYPE_PLANE;
            wall_right.collider.normal = Vector2UnitX * -1.0f;
            world.entities.push_back(wall_right);
        }

        {
            PhysicsBody wall_top{};
            wall_top.pos = { 400.0f, 0.0f };
            wall_top.collider.type = COLLIDER_TYPE_PLANE;
            wall_top.collider.normal = Vector2UnitY;
            world.entities.push_back(wall_top);
        }

        {
            PhysicsBody wall_bottom{};
            wall_bottom.pos = { 400.0f, 800.0f };
            wall_bottom.collider.type = COLLIDER_TYPE_PLANE;
            wall_bottom.collider.normal = Vector2UnitY * -1.0f;
            world.entities.push_back(wall_bottom);
        }
    }

    void Unload() final
    {
        world.entities.clear();
    }

    void Update(float dt) final
    {
        const float time_total = 0.5f;
        static float time = 0.0f;
        time += dt;
        if (time >= time_total)
        {
            time = 0.0f;

            PhysicsBody ball{};
            ball.pos = { 400.0f, 400.0f };
            ball.vel = Vector2Rotate(Vector2UnitY * -1.0f, GetRandomValue(-60, 60) * DEG2RAD) * 100.0f;
            ball.mass_inverse = 1.0f;
            ball.gravity_scale = 1.0f;
            ball.drag = 1.0f;
            ball.collider.type = COLLIDER_TYPE_CIRCLE;
            ball.collider.radius = 20.0f;
            ball.color.r = GetRandomValue(0, 255);
            ball.color.g = GetRandomValue(0, 255);
            ball.color.b = GetRandomValue(0, 255);
            ball.color.a = 255;
            ball.on_collision = OnBallCollision;
            world.entities.push_back(ball);
        }

        for (PhysicsBody& body : world.entities)
            UpdateMotion(&body, dt);

        std::vector<HitPair> hits = DetectCollisions(world.entities);
        ResolveCollisions(hits);
        DispatchCollisionCallbacks(hits, world);
    }

    void Draw() final
    {
        for (PhysicsBody& body : world.entities)
        {
            DrawBody(body, body.color);
        }
    }

private:
    PhysicsWorld world;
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

        circle_light_sticky = {};
        circle_light_sticky.pos = { 200.0f, 400.0f };

        circle_light_sticky.mass_inverse = 1.0f / 2.0f;
        circle_light_sticky.coeff_friction = 0.1f;

        circle_light_sticky.gravity_scale = 1.0f;
        circle_light_sticky.drag = 1.0f;

        circle_light_sticky.collider.type = COLLIDER_TYPE_CIRCLE;
        circle_light_sticky.collider.radius = 20.0f;

        circle_light_sticky.force += launch_force;
    }

    void Update(float dt) final
    {
        if (IsKeyDown(KEY_E))
            plane.collider.normal = Vector2Rotate(plane.collider.normal, 100.0f * DEG2RAD * dt);
        if (IsKeyDown(KEY_Q))
            plane.collider.normal = Vector2Rotate(plane.collider.normal, -100.0f * DEG2RAD * dt);

        UpdateMotion(&circle_light_sticky, dt);

        Vector2 mtv = Vector2Zeros;
        circle_light_sticky.collision = HitTestCirclePlane(circle_light_sticky.pos, circle_light_sticky.collider.radius, plane.pos, plane.collider.normal, &mtv);
        circle_light_sticky.pos += mtv;
    }

    void Draw() final
    {
        DrawBody(plane, LIGHTGRAY);

        DrawBody(circle_light_sticky, RED);

        Vector2 fg = GRAVITY / circle_light_sticky.mass_inverse;
        Vector2 fn = plane.collider.normal * Vector2Length(fg);
        Vector2 ff = Vector2Tangent(circle_light_sticky.vel * -1.0f, plane.collider.normal);

        DrawLineEx(circle_light_sticky.pos, circle_light_sticky.pos + fg, 4.0f, PURPLE);
        DrawLineEx(circle_light_sticky.pos, circle_light_sticky.pos + fn, 4.0f, GREEN);
        DrawLineEx(circle_light_sticky.pos, circle_light_sticky.pos + ff, 4.0f, GOLD);
    }

private:

    // LE6 TODO -- setup the remaining 3 circles accordingly and add them to the simulation!
    PhysicsBody circle_light_sticky;
    //PhysicsBody circle_light_grippy;
    //PhysicsBody circle_heavy_sticky;
    //PhysicsBody circle_heavy_grippy;
    PhysicsBody plane;

    // LE6 TODO -- complete this function
    void DrawForces(PhysicsBody circle_light, PhysicsBody plane)
    {

    }
};

class ImpulseScene : public Scene
{
public:
    void Load() final
    {
        {
            PhysicsBody ground{};
            ground.pos = { 400.0f, 600.0f };
            ground.collider.type = COLLIDER_TYPE_PLANE;
            ground.collider.normal = Vector2UnitY * -1.0f;
            bodies.push_back(ground);
        }

        // LE7 TODO #1
        // TODO -- add bouncy ball vs pool balls vs Galilean Cannon configurations here
        // Consider making 3 separate initialization functions then reloading your scene accordingly to switch configurations
        // Alternatively, you may make 3 separate scenes, do whatever's easiest to you!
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
        for (PhysicsBody& body : bodies)
            body.color = body.collision ? RED : GREEN;


        ResolveCollisions(hits);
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

int main()
{
    InitWindow(800, 800, "Physics-1");
    InitAudioDevice();
    SetTargetFPS(60);

    const char* scene_names[SCENE_COUNT];
    scene_names[SCENE_CIRCLES] = "Circle-Circle Test";
    scene_names[SCENE_CIRCLE_PLANE] = "Circle-Plane Test";
    scene_names[SCENE_BALL_PIT] = "Ball Pit";
    scene_names[SCENE_FRICTION] = "Friction Test (LE6)";
    scene_names[SCENE_IMPULSE] = "Impulse Test (LE7)";

    Scene* scenes[SCENE_COUNT];
    scenes[SCENE_CIRCLES] = new CircleTestScene;
    scenes[SCENE_CIRCLE_PLANE] = new CirclePlaneTestScene;
    scenes[SCENE_BALL_PIT] = new BallPitScene;
    scenes[SCENE_FRICTION] = new FrictionScene;
    scenes[SCENE_IMPULSE] = new ImpulseScene;

    int scene_index = SCENE_COUNT - 1;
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