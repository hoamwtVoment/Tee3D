#pragma once
#include <limits>
#include <locale>
#include <sstream>
#include <string>

namespace tee::wire {
struct ControlsState {
    int down{},edge{},slot{},view{},emote{-1};
    float yaw{},pitch{},zoom{6.75f};
    std::string Consume() {
        std::ostringstream line;
        line.imbue(std::locale::classic());
        // Preserve the exact orientation used for client prediction. Six
        // significant digits can change a near-pole ray or a grazing hit.
        line.precision(std::numeric_limits<float>::max_digits10);
        line<<"i "<<(down|edge)<<' '<<slot<<' '<<view<<' '<<emote<<' '<<yaw<<' '<<pitch<<' '<<zoom;
        edge=slot=0;
        emote=-1;
        return line.str();
    }
};
} // namespace tee::wire
