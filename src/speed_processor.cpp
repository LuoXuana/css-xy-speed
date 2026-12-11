#include "speed_processor.hpp"
#include <algorithm>
#include <cmath>

namespace cssxy {

void SpeedProcessor::Reset() {
    prevValid_ = false;
    prevStep_ = -1.0;
    prevTime_ = 0;
    prevTarget_ = noObserverTarget;
    prevFilterUpdateAt_ = 0;
    prevSmoothedXY_ = 0.0f;
    previousTickDisplayedXY_ = 0.0f;
    hasPreviousTick_ = false;
    peakXY_ = 0.0f;
    peakTimestamp_ = 0;
    hasPeak_ = false;
    current_ = {};
}

void SpeedProcessor::ResetPeak() {
    peakXY_ = 0.0f;
    peakTimestamp_ = 0;
    hasPeak_ = false;
    current_.peakXY = 0.0f;
    current_.hasPeak = false;
}

SpeedSnapshot SpeedProcessor::Update(const SpeedReading& reading, ULONGLONG now, const HudSettings& settings) {
    const bool readingValid =
        reading.step >= 0.0 &&
        std::isfinite(reading.step) &&
        std::isfinite(reading.xy) &&
        reading.xy >= 0.0f &&
        now >= reading.receivedAt &&
        (now - reading.receivedAt) <= 500;

    if (!readingValid) {
        Reset();
        return current_;
    }

    const bool continuous =
        prevValid_ &&
        reading.target == prevTarget_ &&
        reading.receivedAt >= prevTime_ &&
        (reading.receivedAt - prevTime_) <= 500 &&
        reading.step >= prevStep_;

    const bool isLocal = (reading.target == noObserverTarget);
    const float rawSmoothingMs = isLocal ? settings.localSmoothingMs : settings.spectatorSmoothingMs;
    const float smoothingMs = std::isfinite(rawSmoothingMs)
        ? std::clamp(rawSmoothingMs, 0.0f, 500.0f)
        : 0.0f;

    float smoothedXY = reading.xy;
    if (smoothingMs > 0.0f) {
        if (!continuous) {
            smoothedXY = reading.xy;
        } else if (reading.step > prevStep_) {
            const double rawDt = static_cast<double>(reading.receivedAt - prevFilterUpdateAt_) * 0.001;
            const double dt = std::clamp(rawDt, 0.001, 0.25);
            const double tau = static_cast<double>(smoothingMs) * 0.001;
            const double alpha = 1.0 - std::exp(-dt / tau);
            const double next = static_cast<double>(prevSmoothedXY_) +
                                alpha * (static_cast<double>(reading.xy) - static_cast<double>(prevSmoothedXY_));
            smoothedXY = std::isfinite(next) ? static_cast<float>(next) : reading.xy;
        } else {
            smoothedXY = prevSmoothedXY_;
        }
    }

    if (!continuous) {
        previousTickDisplayedXY_ = 0.0f;
        hasPreviousTick_ = false;
    } else if (reading.step > prevStep_) {
        previousTickDisplayedXY_ = prevSmoothedXY_;
        hasPreviousTick_ = true;
    }

    const bool hasDelta = hasPreviousTick_;
    const float delta = hasDelta ? (smoothedXY - previousTickDisplayedXY_) : 0.0f;
    const SpeedVisualState visualState{smoothedXY, delta, true, hasDelta};
    const TrendState trend = ClassifyTrend(settings, visualState);

    const float holdSeconds = std::isfinite(settings.peakHoldSeconds)
        ? std::clamp(settings.peakHoldSeconds, 0.0f, 30.0f)
        : 3.0f;

    if (!continuous || !hasPeak_) {
        peakXY_ = smoothedXY;
        peakTimestamp_ = now;
        hasPeak_ = true;
    } else if (smoothedXY >= peakXY_) {
        peakXY_ = smoothedXY;
        peakTimestamp_ = now;
    } else if (holdSeconds > 0.0f && now >= peakTimestamp_) {
        const double elapsedMs = static_cast<double>(now - peakTimestamp_);
        if (elapsedMs > static_cast<double>(holdSeconds) * 1000.0) {
            peakXY_ = smoothedXY;
            peakTimestamp_ = now;
        }
    }

    if (!continuous || reading.step > prevStep_) {
        prevFilterUpdateAt_ = reading.receivedAt;
    }
    prevValid_ = true;
    prevStep_ = reading.step;
    prevTime_ = reading.receivedAt;
    prevTarget_ = reading.target;
    prevSmoothedXY_ = smoothedXY;

    current_.rawXY = reading.xy;
    current_.smoothedXY = smoothedXY;
    current_.delta = delta;
    current_.peakXY = peakXY_;
    current_.valid = true;
    current_.hasDelta = hasDelta;
    current_.hasPeak = hasPeak_;
    current_.step = reading.step;
    current_.target = reading.target;
    current_.receivedAt = reading.receivedAt;
    current_.trend = trend;
    return current_;
}

} // namespace cssxy
