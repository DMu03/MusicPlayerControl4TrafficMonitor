#pragma once
#include <windows.h>
#include <array>
#include <algorithm>
#include <string>

namespace music {
struct Options {
    static constexpr int maxWidth = 800;
    static constexpr int minButton = 20;
    static constexpr int maxButton = 48;
    static constexpr int text = 4;
    using Order = std::array<int,5>;
    Order order{text,0,1,2,3};
    int width = 248;
    int buttonWidth = 23;
    int speed = 28;
    bool autoGap = true;
    int manualGap = 12;
    bool fixedTrack = false;
    bool scroll = true;
    bool track = true;
    bool artist = true;
    std::array<bool,4> buttons{true, true, true, true};

    int count() const {
        return static_cast<int>(std::count(buttons.begin(), buttons.end(), true));
    }
    // Count only visible neighbours of the text, one per side.
    int edges() const {
        if (!track) return 0;
        bool left=false, right=false, after=false;
        for (int id : order) {
            if (id==text) after=true;
            else if (id>=0 && id<4 && buttons[id]) (after ? right : left)=true;
        }
        return int(left)+int(right);
    }
    int edgeGap() const {
        const int sides=edges();
        if (!sides) return 0;
        if (!autoGap) return manualGap;
        // The text has no half-button padding of its own. Match that padding
        // and add a small separation between the two groups.
        int target=(buttonWidth+1)/2+2;
        if (fixedTrack) return target;
        // Keep narrow layouts from earlier versions usable.
        return std::min(target,std::max(0,width-count()*buttonWidth-40)/sides);
    }
    int gap() const { return edges()*edgeGap(); }
    int controlsWidth() const { return count()*buttonWidth+gap(); }
    int itemWidth() const {
        if (!track) return controlsWidth();
        return fixedTrack ? width+controlsWidth() : width;
    }
    int trackWidth() const { return itemWidth()-controlsWidth(); }
    int minWidth() const { return 40+(fixedTrack ? 0 : controlsWidth()); }
    bool valid() const {
        auto sorted=order;
        std::sort(sorted.begin(),sorted.end());
        return sorted==Order{0,1,2,3,4} && (track || count()) &&
               buttonWidth >= minButton && buttonWidth <= maxButton &&
               manualGap >= 0 && manualGap <= 48 &&
               speed >= 8 && speed <= 100 && width >= 40 && width <= maxWidth &&
               (!track || width >= minWidth());
    }
    bool operator==(const Options&) const = default;
};

class Settings {
    std::wstring hostFile_, localFile_;
public:
    Options current;
    void load(const wchar_t* dir);
    bool save(const Options& next);
    bool edit(HWND parent);
};
}
