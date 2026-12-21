#include "player.h"

namespace music {
namespace {
class Fake final : public Player {
    State state_{L"Mock", L"海边的风", L"Various Artists", false, {true,true,true}, Lyrics::off, {}};
public:
    State read() override { return state_; }
    bool perform(Action action) override {
        switch (action) {
        case Action::previous: state_.title = L"Previous"; break;
        case Action::next: state_.title = L"Next"; break;
        case Action::toggle: state_.playing = !state_.playing; break;
        case Action::lyrics:
            state_.lyrics = state_.lyrics == Lyrics::on ? Lyrics::off : Lyrics::on;
            break;
        }
        return true;
    }
};
}
std::unique_ptr<Player> makePlayer() { return std::make_unique<Fake>(); }
}
