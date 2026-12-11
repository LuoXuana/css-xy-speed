#pragma once
#include "engine_bridge.hpp"
#include "hud_config.hpp"
#include "hud_style.hpp"
#include <cstdint>

namespace cssxy {

struct SpeedSnapshot {
    float rawXY{};
    float smoothedXY{};
    float delta{};
    float peakXY{};
    bool valid{false};
    bool hasDelta{false};
    bool hasPeak{false};
    double step{-1.0};
    std::uint32_t target{noObserverTarget};
    ULONGLONG receivedAt{};
    TrendState trend{TrendState::Steady};

    SpeedVisualState ToVisualState() const {
        return {smoothedXY, delta, valid, hasDelta};
    }

    bool IsFresh(ULONGLONG now) const {
        return valid && now >= receivedAt && (now - receivedAt) <= 500;
    }
};

class SpeedProcessor {
public:
    SpeedSnapshot Update(const SpeedReading& reading, ULONGLONG now, const HudSettings& settings);
    void Reset();
    void ResetPeak();
    const SpeedSnapshot& Current() const { return current_; }

private:
    bool prevValid_{false};
    double prevStep_{-1.0};
    ULONGLONG prevTime_{0};
    std::uint32_t prevTarget_{noObserverTarget};
    ULONGLONG prevFilterUpdateAt_{0};
    float prevSmoothedXY_{0.0f};

    float previousTickDisplayedXY_{0.0f};
    bool hasPreviousTick_{false};

    float peakXY_{0.0f};
    ULONGLONG peakTimestamp_{0};
    bool hasPeak_{false};

    SpeedSnapshot current_{};
};

} // namespace cssxy
