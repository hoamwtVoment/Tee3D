#pragma once
#include <algorithm>
#include <string>
#include <string_view>

namespace ninslash::wire {

// The room sends ordered, reliable, length-prefixed messages. A full frame
// (ASCII map id) establishes the baseline for this connection only. A delta
// replaces runs at 16-bit offsets in the immediately preceding frame.
// Decode before the client is allowed to skip stale simulation snapshots.
struct SnapshotDelta {
    static constexpr unsigned char Tag=0xd1;
    static constexpr size_t Limit=65536;
    std::string baseline;

    std::string Encode(std::string next)
    {
        std::string patch;
        if(next.size()==baseline.size() && !next.empty() && next.size()<=Limit) {
            patch+=char(Tag);
            for(size_t i=0;i<next.size();) {
                if(next[i]==baseline[i]) { ++i; continue; }
                const size_t start=i;
                size_t end=i+1;
                // Include short gaps rather than spending another 3-byte header.
                while(++i<next.size() && i<start+255 && i<end+3)
                    if(next[i]!=baseline[i]) end=i+1;
                if(patch.size()+3+end-start>=next.size()) { patch.clear(); break; }
                patch+=char(start&255);
                patch+=char(start>>8);
                patch+=char(end-start);
                patch.append(next,start,end-start);
                i=end;
            }
        }
        baseline=std::move(next);
        return patch.empty() ? baseline : std::move(patch);
    }

    bool Decode(std::string &message)
    {
        if(message.empty() || message.size()>Limit) return false;
        if(static_cast<unsigned char>(message.front())!=Tag) {
            // Generated maps begin with a six-digit seed. The frame reader validates the map.
            if(message.front()<'0' || message.front()>'9') return false;
            baseline=message;
            return true;
        }
        if(baseline.empty()) return false;
        std::string_view input(message);
        input.remove_prefix(1);
        size_t cursor=0;
        while(!input.empty()) {
            if(input.size()<3) return false;
            const auto *bytes=reinterpret_cast<const unsigned char *>(input.data());
            const size_t start=bytes[0]+256u*bytes[1],count=bytes[2];
            input.remove_prefix(3);
            if(!count || start<cursor || count>input.size() || start+count>baseline.size()) return false;
            input.copy(baseline.data()+start,count);
            input.remove_prefix(count);
            cursor=start+count;
        }
        message=baseline;
        return true;
    }
};
} // namespace ninslash::wire
