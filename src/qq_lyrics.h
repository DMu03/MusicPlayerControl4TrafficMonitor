#pragma once
#include "player.h"
#include <windows.h>
#include <vector>

namespace music {
class QQLyrics final : public DesktopLyrics {
public:
    Lyrics read() override;
    bool toggle() override;
private:
    HWND window_{};
    ULONGLONG retryAt_{};
    std::vector<long> path_{1, 0, 0, 4, 0, 3, 1};
    struct Button {
        HWND window{};
        Lyrics state{};
        POINT center{};
    };
    Button locate();
};
}
