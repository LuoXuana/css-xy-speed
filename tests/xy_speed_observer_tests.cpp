// Exercise the normal engine sampling entry point with a local spectator and
// replicated snapshots. No game process or network connection is required.
#include "engine_bridge.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
struct Player {
    int mode{}, health=100, tick=100;
    std::uint8_t life{}, frame{};
    std::uint32_t target=cssxy::noObserverTarget;
    cssxy::Vec3 localVelocity{300,400,80}, origin{};
    float simulationTime=1;
};
struct World {
    Player viewer, followed;
    int playerClass{}, otherClass{}, handleLookups{};
    std::uint32_t activeHandle=0x10021;
    bool connected=true, dormant=false, playerEntity=true;
};
struct Interface { void** methods; World& world; };
struct Handle {
    std::uint32_t bits;
    Handle(const Handle& h):bits(h.bits) {}
};
bool InGame(Interface* engine) { return engine->world.connected; }
int LocalIndex(Interface*) { return 1; }
Player* LocalEntity(Interface* list,int index) { return index==1?&list->world.viewer:nullptr; }
struct Entities: Interface { Interface* networkable; };
Interface* FromHandle(Entities* list,Handle h) {
    ++list->world.handleLookups;
    return h.bits==list->world.activeHandle?list->networkable:nullptr;
}
void* EntityClass(Interface* entity) {
    return entity->world.playerEntity?&entity->world.playerClass:&entity->world.otherClass;
}
bool Dormant(Interface* entity) { return entity->world.dormant; }
Player* Data(Interface* entity) { return &entity->world.followed; }
void Check(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }

void CheckSpectatorJitter() {
    cssxy::ObserverSpeed tracker;
    cssxy::ObserverPosition p{21,0.f,{},0};
    tracker.Update(p,1000);
    // 64 Hz simulation, position delivered every other tick. A two-snapshot
    // difference would alternate between 0 and 562 u/s for this steady run.
    for (int tick=1;tick<=64;++tick) {
        p.simulationTime=tick/64.f;
        p.origin.x=(tick-tick%2)*281.f/64.f;
        const auto reading=tracker.Update(p,1000+tick*16+(tick%2)*6);
        if (tick>=8) Check(reading.step>=0 && std::abs(reading.xy-281.f)<.05f,
            "constant 281 u/s stays stable across repeated positions and catch-up packets");
    }
    // A real slowdown takes effect in one measurement window.
    for (int tick=1;tick<=8;++tick) {
        p.simulationTime+=1.f/64; p.origin.x+=120.f/64;
        const auto reading=tracker.Update(p,2024+tick*16);
        if (tick==8) Check(std::abs(reading.xy-120.f)<.05f,"real slowdown is visible within 125 ms");
    }
    for (int tick=1;tick<=8;++tick) {
        p.simulationTime+=1.f/64;
        const auto reading=tracker.Update(p,2152+tick*16);
        if (tick==8) Check(reading.xy==0.f && reading.step>=0,"stationary target settles at zero");
    }
    // Equal speed around a right-angle corner: sum the path length instead
    // of drawing a straight line between the two ends of the window.
    for (int tick=1;tick<=8;++tick) {
        p.simulationTime+=1.f/64;
        if (tick<=4) p.origin.x+=4.f; else p.origin.y+=4.f;
        const auto reading=tracker.Update(p,2280+tick*16);
        if (tick==8) Check(std::abs(reading.xy-256.f)<.05f,"turning at constant speed preserves the reading");
    }
}

void CheckConfigurableSpectatorWindows() {
    // windowSeconds == 0.0: immediate segment speed per advancing snapshot, no hysteresis.
    {
        cssxy::ObserverSpeed immediate;
        cssxy::ObserverPosition p{21, 1.0f, {0, 0, 0}, 0};
        Check(immediate.Update(p, 1000, 0.0).step < 0, "0.0s window needs two snapshots");
        p.simulationTime = 1.05f;
        p.origin.x = 15.0f; // 300 u/s
        auto r = immediate.Update(p, 1050, 0.0);
        Check(r.step >= 0 && std::abs(r.xy - 300.0f) < 0.05f, "0.0s window reports immediate first segment speed");
        p.simulationTime = 1.10f;
        p.origin.x = 15.01f; // 0.2 u/s (< 0.5 u/s hysteresis bypassed in 0.0s mode)
        r = immediate.Update(p, 1100, 0.0);
        Check(r.step >= 0 && std::abs(r.xy - 0.2f) < 0.01f, "0.0s window bypasses 0.5 u/s hysteresis");
        p.simulationTime = 1.15f; // stationary
        r = immediate.Update(p, 1150, 0.0);
        Check(r.step >= 0 && r.xy == 0.0f, "0.0s window reports 0 immediately when stationary");
    }

    // windowSeconds == 0.06 vs 0.12 vs 0.30.
    {
        cssxy::ObserverSpeed w06, w12, w30;
        cssxy::ObserverPosition p{21, 0.0f, {0, 0, 0}, 0};
        w06.Update(p, 1000, 0.06);
        w12.Update(p, 1000, 0.12);
        w30.Update(p, 1000, 0.30);

        bool got06 = false, got12 = false, got30 = false;
        for (int i = 1; i <= 10; ++i) {
            p.simulationTime = i * 0.03125f; // 1/32s exact binary fraction
            p.origin.x = i * 9.375f;         // 300 u/s
            const ULONGLONG now = 1000 + static_cast<ULONGLONG>(i * 31);
            const auto r06 = w06.Update(p, now, 0.06);
            const auto r12 = w12.Update(p, now, 0.12);
            const auto r30 = w30.Update(p, now, 0.30);
            if (i == 2) {
                Check(r06.step >= 0 && std::abs(r06.xy - 300.0f) < 0.1f, "0.06s window closes at ~62.5ms");
                Check(r12.step < 0, "0.12s window still accumulating at ~62.5ms");
                Check(r30.step < 0, "0.30s window still accumulating at ~62.5ms");
                got06 = true;
            }
            if (i == 4) {
                Check(r12.step >= 0 && std::abs(r12.xy - 300.0f) < 0.1f, "0.12s window closes at 125ms");
                Check(r30.step < 0, "0.30s window still accumulating at 125ms");
                got12 = true;
            }
            if (i == 10) {
                Check(r30.step >= 0 && std::abs(r30.xy - 300.0f) < 0.1f, "0.30s window closes at 312.5ms");
                got30 = true;
            }
        }
        Check(got06 && got12 && got30, "all window durations verified");
    }

    // Verify 0.12s matches 2-argument Update bit-for-bit.
    {
        cssxy::ObserverSpeed legacy, explicit12;
        cssxy::ObserverPosition p{21, 0.0f, {0, 0, 0}, 0};
        legacy.Update(p, 1000);
        explicit12.Update(p, 1000, 0.12);
        for (int tick = 1; tick <= 20; ++tick) {
            p.simulationTime = tick / 64.0f;
            p.origin.x += (tick % 3 == 0) ? 0.0f : 5.0f;
            const auto a = legacy.Update(p, 1000 + tick * 16);
            const auto b = explicit12.Update(p, 1000 + tick * 16, 0.12);
            Check(a.xy == b.xy && a.step == b.step && a.target == b.target && a.receivedAt == b.receivedAt,
                "0.12s window is bit-for-bit identical to legacy Update");
        }
    }

    // Invalid / negative / NaN / Inf clamping (non-finite or < 0 -> 0.0, > 0.5 -> 0.5).
    {
        cssxy::ObserverSpeed neg, nanW, infW, hugeW;
        cssxy::ObserverPosition p{21, 0.0f, {0, 0, 0}, 0};
        neg.Update(p, 1000, -1.0);
        nanW.Update(p, 1000, std::numeric_limits<double>::quiet_NaN());
        infW.Update(p, 1000, std::numeric_limits<double>::infinity());
        hugeW.Update(p, 1000, 5.0);

        p.simulationTime = 0.05f;
        p.origin.x = 15.0f; // 300 u/s
        Check(std::abs(neg.Update(p, 1050, -1.0).xy - 300.0f) < 0.1f, "negative window clamps to 0.0s immediate");
        Check(std::abs(nanW.Update(p, 1050, std::numeric_limits<double>::quiet_NaN()).xy - 300.0f) < 0.1f,
            "NaN window sanitizes to 0.0s immediate");
        Check(std::abs(infW.Update(p, 1050, std::numeric_limits<double>::infinity()).xy - 300.0f) < 0.1f,
            "+Inf window sanitizes to 0.0s immediate");
        // Finite > 0.5 clamps to 0.5s; at 0.05s it should still be accumulating (step < 0).
        Check(hugeW.Update(p, 1050, 5.0).step < 0, ">0.5s window clamps to 0.5s");

        // Advance to 0.50s (within <=0.5s step gap) -> clamped 0.5s window closes.
        p.simulationTime = 0.50f;
        p.origin.x = 150.0f; // 300 u/s total over 0.50s
        Check(std::abs(hugeW.Update(p, 1500, 5.0).xy - 300.0f) < 0.1f,
            "huge clamped 0.5s window closes at 0.50s");
    }
}
}
namespace cssxy {
struct EngineTestFixture {
    static void Bind(Engine& instance,Interface& view,Entities& list) {
        instance.engine_=&view; instance.entities_=&list; instance.playerClass_=&view.world.playerClass;
        instance.offsets_={{"m_iObserverMode",int{offsetof(Player,mode)}},{"m_iHealth",int{offsetof(Player,health)}},
            {"m_nTickBase",int{offsetof(Player,tick)}},{"m_lifeState",int{offsetof(Player,life)}},
            {"m_hObserverTarget",int{offsetof(Player,target)}},{"m_vecVelocity[0]",int{offsetof(Player,localVelocity)}},
            {"csnonlocaldata.m_vecOrigin",int{offsetof(Player,origin)}},{"m_flSimulationTime",int{offsetof(Player,simulationTime)}},
            {"m_ubInterpolationFrame",int{offsetof(Player,frame)}}};
        instance.initialized_=true;
    }
};
}
int main() {
    try {
        CheckSpectatorJitter();
        CheckConfigurableSpectatorWindows();
        World world;
        std::array<void*,27> viewMethods{}; std::array<void*,4> listMethods{}; std::array<void*,12> netMethods{};
        viewMethods[12]=reinterpret_cast<void*>(&LocalIndex); viewMethods[26]=reinterpret_cast<void*>(&InGame);
        listMethods[1]=reinterpret_cast<void*>(&FromHandle); listMethods[3]=reinterpret_cast<void*>(&LocalEntity);
        netMethods[2]=reinterpret_cast<void*>(&EntityClass); netMethods[8]=reinterpret_cast<void*>(&Dormant);
        netMethods[11]=reinterpret_cast<void*>(&Data);
        Interface view{viewMethods.data(),world}, net{netMethods.data(),world};
        Entities list{{listMethods.data(),world},&net};
        cssxy::Engine engine;
        cssxy::EngineTestFixture::Bind(engine,view,list);
        Check(engine.ReadSpeed(1000).xy==500 && world.handleLookups==0,"local player uses its own velocity");
        world.viewer.health=0; world.viewer.life=2; world.viewer.mode=4;
        world.viewer.target=world.activeHandle;
        Check(engine.ReadSpeed(1010).step<0,"first-person observer starts without an old reading");
        world.followed.simulationTime+=.125f; world.followed.origin={75,100,900};
        Check(engine.ReadSpeed(1210).xy==1000,"first-person spectator follows the target while the viewer is dead");
        world.viewer.mode=5;
        Check(engine.ReadSpeed(1220).xy==1000,"chase camera follows the same target");
        world.viewer.mode=6;
        const auto calls=world.handleLookups;
        Check(engine.ReadSpeed(1230).step<0 && world.handleLookups==calls,"roaming ignores the previous target");
        world.viewer.mode=5;
        Check(engine.ReadSpeed(1240).step<0,"resuming chase waits for fresh samples");
        world.dormant=true;
        Check(engine.ReadSpeed(1250).step<0,"dormant targets remain hidden");
        world.dormant=false; world.playerEntity=false;
        Check(engine.ReadSpeed(1260).step<0,"non-player targets remain hidden");
        world.playerEntity=true; world.viewer.target+=0x10000;
        Check(engine.ReadSpeed(1270).step<0,"recycled entity slots cannot match an old serial");
        world.viewer.mode=0; world.viewer.life=0; world.viewer.health=100;
        Check(engine.ReadSpeed(1280).xy==500,"respawn restores local speed");
        world.connected=false;
        Check(engine.ReadSpeed(1290).step<0,"disconnected viewer has no speed");

        // Configurable observer window via Engine::ReadSpeed(now, windowSeconds)
        world.connected=true;
        world.viewer.health=0; world.viewer.life=2; world.viewer.mode=4;
        world.viewer.target=world.activeHandle;
        world.followed.simulationTime=2.0f; world.followed.origin={0,0,0};
        Check(engine.ReadSpeed(2000, 0.0).step<0,"0.0s window initializes baseline");
        world.followed.simulationTime=2.04f; world.followed.origin={16.0f,0,0}; // 400 u/s in 40ms
        Check(std::abs(engine.ReadSpeed(2040, 0.0).xy - 400.0f) < 0.1f,
            "Engine::ReadSpeed with 0.0s window computes immediate segment speed");

        std::cout<<"PASS: spectator target selection, replicated speed, roaming, configurable windows and respawn\n";
        return 0;
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
