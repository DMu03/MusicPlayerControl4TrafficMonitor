#include "player.h"
#include "qq_lyrics.h"

namespace music {
std::unique_ptr<Player> makePlayer() {
    return makeSessionPlayer(L"QQ 音乐", L"QQMusic.exe", std::make_unique<QQLyrics>());
}
}
