#include "Preferences.h"

#include "SqliteSettings.h"

namespace phy104 {

IPreferences& preferences() {
    static SqliteSettings settings;
    return settings;
}

} // namespace phy104
