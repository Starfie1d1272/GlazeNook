#pragma once
#include "platform/windows/desktop_icons/desktop_icons_port.h"
#include <optional>
namespace lume::platform::windows {
// The original visibility is captured only before a request, and survives
// delayed or failed acknowledgements until recovery. False is a real value,
// not "no ownership": Explorer may have been set to hide its own icons.
class DesktopVisibilityOwnership {
public:
    void Request(bool before) noexcept { if(!original_.has_value()) original_=before; }
    std::optional<bool> Original() const noexcept { return original_; }
    bool Restore(const DesktopIconsTarget& target) const {
        return !original_.has_value() || !ValidDesktopIconsTarget(target) ||
            SetDesktopIconsVisible(target,*original_) == DesktopVisibilityResult::Applied;
    }
private:
    std::optional<bool> original_;
};
}
