#pragma once
#include "player.h"
#include <windows.h>
#include <deque>
#include <mutex>
#include <optional>

namespace music {
class Engine {
public:
    void request(std::optional<Action> action = std::nullopt) noexcept;
    State snapshot();
    void nextFrame(HWND window, RECT rect, DWORD delay);

private:
    static DWORD WINAPI worker(void* context) noexcept;
    void run();
    void publish(State state);
    std::mutex mutex_;
    State state_;
    std::deque<Action> queue_;
    HANDLE event_{};
    HMODULE library_{};
    HWND frameWindow_{};
    RECT frameRect_{};
    ULONGLONG frameDue_{};
    bool refresh_{};
    ULONGLONG lastPoll_{};
};
}
