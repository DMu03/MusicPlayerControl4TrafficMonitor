#pragma once
#include <windows.h>
#include <algorithm>
#include <string>

namespace music {
struct Scroll {
    std::wstring title,artist;
    ULONGLONG since{};
    DWORD delay{};

    void begin(const std::wstring& song, const std::wstring& singer, ULONGLONG now) {
        delay=0;
        if (!since || song!=title || singer!=artist) {
            title=song;
            artist=singer;
            since=now;
        }
    }

    // Readable pauses at both ends, independent of the host polling interval.
    int offset(int overflow, int pixelsPerSecond, ULONGLONG now) {
        if (overflow<=0 || pixelsPerSecond<=0) return 0;
        constexpr ULONGLONG hold=1400;
        const auto travel=(1000ULL*overflow+pixelsPerSecond-1)/pixelsPerSecond;
        const auto leg=hold+travel;
        const auto phase=(now-since)%(leg*2);
        const auto t=phase%leg;
        const auto next=t<hold ? DWORD(hold-t) : DWORD(40);
        delay=delay ? std::min(delay,next) : next;
        const int moved=t<hold ? 0 : static_cast<int>((t-hold)*overflow/travel);
        return phase<leg ? moved : overflow-moved;
    }
};
}
