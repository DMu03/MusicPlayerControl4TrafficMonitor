#pragma once
#include <array>
#include <memory>
#include <string>

namespace music {
enum class Action { previous, toggle, next, lyrics };
enum class Lyrics { unavailable, off, on };
struct State {
    std::wstring player;
    std::wstring title;
    std::wstring artist;
    bool playing{};
    std::array<bool, 3> transport{};
    Lyrics lyrics{};
    std::wstring notice;

    bool can(Action action) const {
        if (action == Action::lyrics) return lyrics != Lyrics::unavailable;
        return transport.at(static_cast<size_t>(action));
    }
};

// All calls run serially on the same MTA worker. Never keep host/UI pointers here.
struct Player {
    virtual ~Player() = default;
    virtual State read() = 0;
    virtual bool perform(Action action) = 0;
};

struct DesktopLyrics {
    virtual ~DesktopLyrics() = default;
    virtual Lyrics read() = 0;
    virtual bool toggle() = 0;
};

std::unique_ptr<Player> makeSessionPlayer(std::wstring name, std::wstring sourceId,
                                          std::unique_ptr<DesktopLyrics> lyrics = nullptr);
std::unique_ptr<Player> makePlayer();
}
