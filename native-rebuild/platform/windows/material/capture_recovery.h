#pragma once

#include <cstdint>
#include <unordered_map>

namespace lume_glass {

struct CaptureTarget {
    std::uint32_t process = 0;
    std::uint32_t thread = 0;
    std::uint32_t windowClass = 0;
    std::uint32_t style = 0;

    bool operator==(const CaptureTarget& other) const noexcept {
        return process == other.process && thread == other.thread &&
            windowClass == other.windowClass && style == other.style;
    }
};

inline constexpr bool IsCaptureServiceFailure(std::uint32_t error) noexcept {
    switch (error) {
    case 0x80070422u: // ERROR_SERVICE_DISABLED
    case 0x80080005u: // CO_E_SERVER_EXEC_FAILURE
    case 0x800706bau: // RPC_S_SERVER_UNAVAILABLE
    case 0x80010108u: // RPC_E_DISCONNECTED
        return true;
    default:
        return false;
    }
}

inline constexpr bool IsRejectedCaptureTarget(std::uint32_t error) noexcept {
    switch (error) {
    case 0xc000000du: // STATUS_INVALID_PARAMETER returned directly by WGC
    case 0xd000000du: // HRESULT_FROM_NT(STATUS_INVALID_PARAMETER)
    case 0x80070057u: // E_INVALIDARG
    case 0x80070005u: // E_ACCESSDENIED from WGC, separate from the permission gate
    case 0x80070006u: // E_HANDLE
    case 0x80070578u: // ERROR_INVALID_WINDOW_HANDLE
        return true;
    default:
        return false;
    }
}

struct CaptureBackoff {
    unsigned failures = 0;
    std::uint64_t retryAt = 0;

    bool Stopped() const noexcept { return retryAt == UINT64_MAX; }
    bool Due(std::uint64_t now) const noexcept { return !Stopped() && now >= retryAt; }
};

// Owned by the shared registry and used under its mutex. Failure history
// survives retirement of the capture, including the last widget detaching.
template<class Window>
class CaptureRecovery {
public:
    bool CanStart(Window window, CaptureTarget target, std::uint64_t now) {
        if (probe_ || !service_.Due(now)) return false;
        const auto found = targets_.find(window);
        if (found == targets_.end()) return true;
        if (found->second.target == target) return found->second.backoff.Due(now);
        targets_.erase(found);
        return true;
    }

    void Starting(Window window) noexcept {
        if (service_.failures) probe_ = window;
    }

    void Retired(Window window) noexcept {
        if (probe_ == window) probe_ = {};
    }

    void FrameReady(Window window) {
        targets_.erase(window);
        if (probe_ == window) service_ = {};
        Retired(window);
    }

    CaptureBackoff Failed(Window window, CaptureTarget target, std::uint32_t error, std::uint64_t now) {
        const bool isProbe = probe_ == window;
        Retired(window);
        if (IsCaptureServiceFailure(error)) {
            if (error == 0x80070422u) {
                service_ = {1, UINT64_MAX};
                probe_ = {};
            } else if (!service_.failures || isProbe) {
                // Coalesce failures from sessions already in flight.
                ++service_.failures;
                service_.retryAt = service_.failures >= 3 ? UINT64_MAX :
                    now + (service_.failures == 1 ? 30000 : 60000);
            }
            return service_;
        }

        auto& entry = targets_[window];
        if (!(entry.target == target)) entry = {target, {}};
        auto& backoff = entry.backoff;
        constexpr unsigned delays[] = {1000, 2000, 4000, 8000, 16000, 30000, 60000};
        const unsigned limit = IsRejectedCaptureTarget(error) ? 2 : 8;
        ++backoff.failures;
        backoff.retryAt = backoff.failures >= limit ? UINT64_MAX : now + delays[backoff.failures - 1];
        return backoff;
    }

    template<class IsLive>
    void Prune(IsLive live) {
        if (probe_ && !live(probe_)) probe_ = {};
        for (auto it = targets_.begin(); it != targets_.end();) {
            if (!live(it->first)) it = targets_.erase(it);
            else ++it;
        }
    }

    void Reset() {
        targets_.clear();
        service_ = {};
        probe_ = {};
    }

private:
    struct Entry { CaptureTarget target{}; CaptureBackoff backoff; };
    std::unordered_map<Window, Entry> targets_;
    CaptureBackoff service_;
    Window probe_{};
};

} // namespace lume_glass
