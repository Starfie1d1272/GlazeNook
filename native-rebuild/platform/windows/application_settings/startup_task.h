#pragma once
#include <string>

namespace lume::platform::windows {
// Retire the duplicate task created by older versions. Only a matching
// Glimm/GlazeNook executable, our arguments and registration metadata qualify.
bool RemoveLegacyStartupTask();
}
