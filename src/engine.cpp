#include "engine.h"
#include <winrt/base.h>

namespace music {
State Engine::snapshot() {
    std::lock_guard lock(mutex_);
    return state_;
}

void Engine::publish(State state) {
    std::lock_guard lock(mutex_);
    state_ = std::move(state);
}

// One-shot repaint. If the window is hidden or the text now fits, the next
// draw won't request another frame. No timer callback can outlive the DLL.
void Engine::nextFrame(HWND window, RECT rect, DWORD delay) {
    std::lock_guard lock(mutex_);
    if (!event_ || !window) return;
    frameWindow_=window;
    frameRect_=rect;
    frameDue_=GetTickCount64()+delay;
    SetEvent(event_);
}

void Engine::request(std::optional<Action> action) noexcept {
    try {
        std::lock_guard lock(mutex_);
        if (action && (queue_.size() >= 8 || !state_.can(*action))) return;
        const auto now = GetTickCount64();
        if (!action && event_ && now - lastPoll_ < 500) return;
        if (!event_) {
            // API 7 has no shutdown callback. Hold a reference until the worker
            // has released its COM objects, including during a host unload.
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                    reinterpret_cast<LPCWSTR>(&worker), &library_)) return;
            event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            HANDLE thread = event_ ? CreateThread(nullptr, 0, worker, this, 0, nullptr) : nullptr;
            if (!thread) {
                if (event_) CloseHandle(event_);
                event_ = nullptr;
                FreeLibrary(library_);
                return;
            }
            CloseHandle(thread);
        }
        if (action) queue_.push_back(*action);
        else {
            lastPoll_ = now;
            refresh_ = true;
        }
        SetEvent(event_);
    } catch (...) { /* Never unwind through a host callback. */ }
}

DWORD WINAPI Engine::worker(void* context) noexcept {
    auto& self = *static_cast<Engine*>(context);
    // Capture this worker's reference before a later request can start a new worker.
    HMODULE module = self.library_;
    bool initialized = false;
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        initialized = true;
        self.run();
    } catch (...) {
        std::lock_guard lock(self.mutex_);
        CloseHandle(self.event_);
        self.event_ = nullptr;
        self.queue_.clear();
        self.refresh_ = false;
    }
    if (initialized) winrt::uninit_apartment();
    FreeLibraryAndExitThread(module, 0);
}

void Engine::run() {
    auto player = makePlayer();
    auto errorUntil = ULONGLONG{};
    for (;;) {
        DWORD timeout=15000;
        {
            std::lock_guard lock(mutex_);
            const auto now=GetTickCount64();
            if (frameWindow_) timeout=frameDue_>now ? DWORD(frameDue_-now) : 0;
        }
        auto wait = WaitForSingleObject(event_,timeout);
        std::optional<Action> action;
        {
            std::lock_guard lock(mutex_);
            if (frameWindow_ && GetTickCount64()>=frameDue_) {
                DWORD pid{};
                GetWindowThreadProcessId(frameWindow_,&pid);
                if (pid==GetCurrentProcessId() && IsWindowVisible(frameWindow_))
                    InvalidateRect(frameWindow_,&frameRect_,FALSE);
                frameWindow_=nullptr;
                wait=WAIT_OBJECT_0;
            }
            if (queue_.empty() && !refresh_) {
                if (wait != WAIT_OBJECT_0 && !frameWindow_) {
                    // Detach under the same lock used by request() to avoid lost wakeups.
                    CloseHandle(event_);
                    event_ = nullptr;
                    return;
                }
                continue;
            }
            if (!queue_.empty()) {
                action = queue_.front();
                queue_.pop_front();
                if (!queue_.empty()) SetEvent(event_);
            }
            refresh_ = false;
        }
        try {
            if (action) {
                bool ok = player->perform(*action);
                errorUntil = ok ? 0 : GetTickCount64() + 3000;
                if (ok && *action != Action::lyrics) Sleep(100);
            }
            auto state = player->read();
            if (GetTickCount64() < errorUntil) state.notice = L"播放器未确认操作，请检查播放器状态";
            publish(std::move(state));
        } catch (...) {
            State s;
            s.notice = L"媒体会话已断开，正在重试";
            publish(std::move(s));
            player = makePlayer();
        }
    }
}
}
