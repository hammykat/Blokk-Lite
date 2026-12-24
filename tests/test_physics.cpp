#include "TestFramework.hpp"
#include "../src/Engine.hpp"
#include "../src/GameObject.hpp"

namespace { EngineConfig Headless() { EngineConfig c; c.headless = true; return c; } }

TEST(dynamic_object_falls_with_gravity) {
    Engine engine(Headless());
    engine.SetGravity(1000.0f);
    ObjectCreationData cd{ .position = { 0, 0 } };
    GameObject<ObjectType::Dynamic> obj(cd);
    for (int i = 0; i < 60; ++i) engine.Update(1.0f / 60.0f);
    CHECK(obj.GetPosition().y > 400.0f);
    CHECK(obj.GetVelocity().y > 0.0f);
}

TEST(dynamic_object_lands_on_static_floor_and_stops) {
    Engine engine(Headless());
    engine.SetGravity(1000.0f);
    ObjectCreationData floorData{ .position = { 0, 200 } };
    GameObject<ObjectType::Static> floor(floorData);
    floor.SetCollisionRect(Rect{ 0, 0, 200, 16 });
    ObjectCreationData boxData{ .position = { 50, 0 } };
    GameObject<ObjectType::Dynamic> box(boxData);
    box.SetCollisionRect(Rect{ 0, 0, 16, 16 });
    for (int i = 0; i < 300; ++i) engine.Update(1.0f / 60.0f);
    CHECK_NEAR(box.GetPosition().y, 184.0, 0.5);
    CHECK_NEAR(box.GetVelocity().y, 0.0, 0.01);
    CHECK(box.IsOnGround());
}

TEST(g1_corner_of_four_chunks_is_resolved_exactly_once) {
    // Regression for G1: a static floor spanning several chunks (here x=0..1024, which touches chunks 0, 1 and 2 at
    // the 512px chunk boundary) must be resolved against a resting object only ONCE per axis per frame, not once
    // per neighboring chunk the object also queries.
    Engine engine(Headless());
    ObjectCreationData floorData{ .position = { 0, 0 } };
    GameObject<ObjectType::Static> floor(floorData);
    floor.SetCollisionRect(Rect{ 0, 0, 1024, 16 });

    ObjectCreationData boxData{ .position = { 504, -100 } }; // x: 504..520 straddles the x=512 chunk boundary
    GameObject<ObjectType::Dynamic> box(boxData);
    box.SetCollisionRect(Rect{ 0, 0, 16, 16 });
    engine.SetGravity(2000.0f);

    for (int i = 0; i < 120; ++i) engine.Update(1.0f / 60.0f); // fall and settle
    CHECK_NEAR(box.GetPosition().y, -16.0, 0.5);
    CHECK_NEAR(box.GetVelocity().y, 0.0, 0.01);

    engine.Update(1.0f / 60.0f); // one more frame while resting, straddling 2 x-chunks over the same floor
    int hits = 0;
    for (const ContactEvent& c : engine.GetContactEvents()) if (c.solid) ++hits;
    CHECK(hits == 1);
}

TEST(g5_velocity_used_in_resolution_is_the_objects_own) {
    Engine engine(Headless());
    ObjectCreationData platformData{ .position = { 0, 100 } };
    GameObject<ObjectType::Static> platform(platformData);
    platform.SetCollisionRect(Rect{ 0, 0, 100, 8 });
    platform.SetOneWay(true);
    ObjectCreationData aData{ .position = { 0, 50 }, .velocity = { 0, 2000 } };
    GameObject<ObjectType::Dynamic> a(aData);
    a.SetCollisionRect(Rect{ 0, 0, 8, 8 });
    a.SetGravityScale(0.0f);
    ObjectCreationData bData{ .position = { 50, 150 }, .velocity = { 0, -2000 } };
    GameObject<ObjectType::Dynamic> b(bData);
    b.SetCollisionRect(Rect{ 0, 0, 8, 8 });
    b.SetGravityScale(0.0f);
    for (int i = 0; i < 10; ++i) engine.Update(1.0f / 60.0f);
    CHECK_NEAR(a.GetPosition().y, 92.0, 1.0);
    CHECK(b.GetPosition().y < 100.0f);
}

TEST(one_way_platform_does_not_block_from_below) {
    Engine engine(Headless());
    ObjectCreationData platformData{ .position = { 0, 100 } };
    GameObject<ObjectType::Static> platform(platformData);
    platform.SetCollisionRect(Rect{ 0, 0, 100, 8 });
    platform.SetOneWay(true);
    ObjectCreationData upData{ .position = { 0, 200 }, .velocity = { 0, -300 } };
    GameObject<ObjectType::Dynamic> rising(upData);
    rising.SetCollisionRect(Rect{ 0, 0, 8, 8 });
    rising.SetGravityScale(0.0f);
    for (int i = 0; i < 120; ++i) engine.Update(1.0f / 60.0f);
    CHECK(rising.GetPosition().y < 50.0f);
}

TEST(trigger_reports_overlap_but_never_blocks) {
    Engine engine(Headless());
    ObjectCreationData triggerData{ .position = { 0, 0 } };
    GameObject<ObjectType::Static> trigger(triggerData);
    trigger.SetCollisionRect(Rect{ 0, 0, 32, 32 });
    trigger.SetTrigger(true);
    ObjectCreationData moverData{ .position = { -50, 0 }, .velocity = { 1000, 0 } };
    GameObject<ObjectType::Dynamic> mover(moverData);
    mover.SetCollisionRect(Rect{ 0, 0, 8, 8 });
    mover.SetGravityScale(0.0f);
    bool sawOverlap = false;
    for (int i = 0; i < 10; ++i) {
        engine.Update(1.0f / 60.0f);
        for (const ContactEvent& c : engine.GetContactEvents()) if (!c.solid) sawOverlap = true;
    }
    CHECK(sawOverlap);
    CHECK(mover.GetPosition().x > 50.0f);
}

TEST(layer_mask_excludes_collision) {
    Engine engine(Headless());
    ObjectCreationData wallData{ .position = { 0, 0 } };
    GameObject<ObjectType::Static> wall(wallData);
    wall.SetCollisionRect(Rect{ 0, 0, 16, 1000 });
    wall.SetCollisionLayer(2);
    ObjectCreationData ghostData{ .position = { -20, 0 }, .velocity = { 300, 0 } };
    GameObject<ObjectType::Dynamic> ghost(ghostData);
    ghost.SetCollisionRect(Rect{ 0, 0, 8, 8 });
    ghost.SetGravityScale(0.0f);
    ghost.SetCollisionMask(~(1u << 2));
    for (int i = 0; i < 20; ++i) engine.Update(1.0f / 60.0f);
    CHECK(ghost.GetPosition().x > 30.0f);
}

TEST(destroying_object_during_collision_callback_is_safe) {
    Engine engine(Headless());
    ObjectCreationData floorData{ .position = { 0, 16 } };
    GameObject<ObjectType::Static> floor(floorData);
    floor.SetCollisionRect(Rect{ 0, 0, 64, 16 });
    auto* cd = new ObjectCreationData{ .position = { 0, 0 }, .velocity = { 0, 200 } }; // falls into the floor on its own
    auto* box = new GameObject<ObjectType::Dynamic>(*cd);
    box->SetCollisionRect(Rect{ 0, 0, 16, 16 });
    box->SetGravityScale(0.0f);
    bool destroyed = false;
    for (int i = 0; i < 30 && !destroyed; ++i) {
        engine.Update(1.0f / 60.0f);
        for (const ContactEvent& c : engine.GetContactEvents())
            if (c.solid && !destroyed) { delete box; destroyed = true; }
    }
    CHECK(destroyed);
    CHECK(engine.GetDynamicObjectCount() == 0);
    engine.Update(1.0f / 60.0f); // must not crash with the object gone
    delete cd;
}

TEST(removed_id_is_reused) {
    Engine engine(Headless());
    ObjectCreationData cd{ .position = { 0, 0 } };
    auto* a = new GameObject<ObjectType::Dynamic>(cd);
    const ObjectID idA = a->GetID();
    delete a;
    CHECK(engine.GetDynamicObject(idA) == nullptr);
    GameObject<ObjectType::Dynamic> b(cd);
    CHECK(b.GetID() == idA);
    CHECK(engine.GetDynamicObject(idA) == &b);
}

TEST(pushable_dynamic_objects_separate) {
    Engine engine(Headless());
    ObjectCreationData aData{ .position = { 0, 0 } };
    GameObject<ObjectType::Dynamic> a(aData);
    a.SetCollisionRect(Rect{ 0, 0, 16, 16 });
    a.SetGravityScale(0.0f);
    ObjectCreationData bData{ .position = { 8, 0 } };
    GameObject<ObjectType::Dynamic> b(bData);
    b.SetCollisionRect(Rect{ 0, 0, 16, 16 });
    b.SetGravityScale(0.0f);
    for (int i = 0; i < 10; ++i) engine.Update(1.0f / 60.0f);
    CHECK(b.GetPosition().x - a.GetPosition().x >= 15.5f);
}

TEST(update_callback_runs_every_update_with_delta) {
    // Regression for the callback API: SetUpdateFunction used a private member-pointer type that derived classes
    // could not use. Lambdas capturing 'this' must work, and must receive the real delta time.
    Engine engine(Headless());
    ObjectCreationData cd{ .position = { 0, 0 } };
    GameObject<ObjectType::Dynamic> obj(cd);
    int calls = 0;
    float lastDelta = 0.0f;
    obj.SetUpdateFunction([&](float dt) { ++calls; lastDelta = dt; });
    for (int i = 0; i < 5; ++i) engine.Update(0.02f);
    CHECK(calls == 5);
    CHECK_NEAR(lastDelta, 0.02, 1e-6);
    obj.SetUpdateFunction(nullptr);
    engine.Update(0.02f);
    CHECK(calls == 5); // cleared callbacks no longer run
}

TEST(dynamic_collision_callback_fires_on_overlap) {
    Engine engine(Headless());
    ObjectCreationData aData{ .position = { 0, 0 } };
    GameObject<ObjectType::Dynamic> a(aData);
    a.SetCollisionRect(Rect{ 0, 0, 16, 16 });
    a.SetGravityScale(0.0f);
    ObjectCreationData bData{ .position = { 4, 4 } };
    GameObject<ObjectType::Dynamic> b(bData);
    b.SetCollisionRect(Rect{ 0, 0, 16, 16 });
    b.SetGravityScale(0.0f);
    int hits = 0;
    a.SetDynamicCollisionFunction([&](GameObject<ObjectType::Dynamic>&) { ++hits; });
    engine.Update(1.0f / 60.0f);
    CHECK(hits >= 1);
}
