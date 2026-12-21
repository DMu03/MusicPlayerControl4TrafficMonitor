#pragma once
#include "player.h"
#include "options.h"
#include <optional>

namespace music {
struct Layout {
    RECT bounds{}, text{};
    std::array<RECT,4> slots{};

    Layout() = default;
    Layout(int x, int y, int w, int h, int dpi, Options const& opt = {})
        : bounds{x, y, x+w, y+h} {
        int n=opt.count();
        if (!n) { text=bounds; return; }
        int buttons=std::min(w, MulDiv(n*opt.buttonWidth,dpi,96));
        int available=w-buttons;
        int allocated=opt.track ? std::min(available,MulDiv(opt.trackWidth()+opt.gap(),dpi,96)) : 0;
        int pos=x+(available-allocated)/2;
        int index=0;
        for (int id : opt.order) {
            if (id==Options::text) {
                if (!opt.track) continue;
                // Round the combined gap once, then split it to within one device pixel.
                const int gap=std::min(allocated,MulDiv(opt.gap(),dpi,96));
                const int before=index==0 ? 0 : index==n ? gap : gap/2;
                text={pos+before,y,pos+allocated-gap+before,y+h};
                pos+=allocated;
            } else if (opt.buttons[id]) {
                int step=MulDiv(buttons,index+1,n)-MulDiv(buttons,index,n);
                slots[id]={pos,y,pos+step,y+h};
                pos+=step;
                ++index;
            }
        }
    }

    RECT button(int index) const { return slots.at(index); }
    std::optional<Action> hit(int x, int y) const {
        for (int i=0; i<4; ++i) {
            auto const& r = slots[i];
            if (x >= r.left && x < r.right && y >= r.top && y < r.bottom)
                return static_cast<Action>(i);
        }
        return {};
    }
};
}
