#pragma once
#include "Renderer.h"
#include <iosfwd>

namespace tee {
struct App;
HRESULT RunBenchmark(App &app,const std::filesystem::path &folder,std::ostream &log);
}
