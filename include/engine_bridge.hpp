#pragma once
#include <Windows.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace cssxy {
struct Vec3 { float x{},y{},z{}; };
inline constexpr std::uint32_t noObserverTarget=UINT32_MAX;
struct SpeedReading {
    float xy{};
    double step=-1; // Local physics tick, or the observed snapshot's simulation time.
    std::uint32_t target=noObserverTarget;
    ULONGLONG receivedAt{};
};
struct ObserverPosition {
    std::uint32_t target=noObserverTarget;
    float simulationTime{};
    Vec3 origin{};
    int interpolationFrame{};
};
class ObserverSpeed {
public:
    SpeedReading Update(const ObserverPosition& current, ULONGLONG now);
    SpeedReading Update(const ObserverPosition& current, ULONGLONG now, double windowSeconds);
private:
    ObserverPosition previous_{};
    ULONGLONG receivedAt_{};
    SpeedReading cached_{};
    double windowStart_{}, lastMovement_{}, distance_{};
};
// CS:S x64 build 11345315 / 11003710 input ABI. The HUD never writes these fields.
struct UserCmd {
    void* vptr; int commandNumber,tickCount; Vec3 angles;
    float forward,side,up; std::uint32_t buttons; std::uint8_t impulse,pad[3];
    int weaponSelect,weaponSubtype,randomSeed; short mouseX,mouseY;
    bool predicted; std::uint8_t tail[7];
};
static_assert(sizeof(UserCmd)==72 && offsetof(UserCmd,angles)==16 && offsetof(UserCmd,buttons)==40);
class Engine {
public:
    bool Initialize(std::string& error);
    SpeedReading ReadSpeed(ULONGLONG now, double observerWindowSeconds = 0.12);
    // Queue only the local menu commands used by the position editor.
    bool ClientCommand(const char* command) const;
    void* CreateMoveAddress() const { return createMove_; }
private:
    friend struct EngineTestFixture;
    bool ReadObserverPosition(const std::byte* viewer,ObserverPosition& position) const;
    void *client_{},*entities_{},*engine_{},*createMove_{};
    const void* playerClass_{};
    std::unordered_map<std::string,int> offsets_;
    ObserverSpeed observer_;
    bool initialized_{};
};
extern Engine engine;
}
