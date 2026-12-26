#pragma once
#include "Common.h"
#include <filesystem>
#include <iosfwd>

namespace tee {
struct App;
HRESULT RecordMotion(App &app, const std::filesystem::path &folder, std::ostream &log, bool ninjaReplay);
}
