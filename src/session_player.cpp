#include "player.h"
#include <windows.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <chrono>
#include <cwchar>

namespace music {
namespace {
using namespace winrt::Windows::Media::Control;
using Manager = GlobalSystemMediaTransportControlsSessionManager;
using Session = GlobalSystemMediaTransportControlsSession;
using Status = GlobalSystemMediaTransportControlsSessionPlaybackStatus;
using namespace std::chrono_literals;

template<class T>
T awaitResult(winrt::Windows::Foundation::IAsyncOperation<T> const& task) {
    using winrt::Windows::Foundation::AsyncStatus;
    if (task.wait_for(1500ms) != AsyncStatus::Completed) {
        task.Cancel();
        throw winrt::hresult_error(E_FAIL);
    }
    return task.GetResults();
}

class SessionPlayer final : public Player {
    Manager manager_{nullptr};
    std::wstring name_, sourceId_;
    std::unique_ptr<DesktopLyrics> lyrics_;

    Session findSession() {
        if (!manager_) manager_ = awaitResult(Manager::RequestAsync());
        Session selected{nullptr};
        for (auto const& session : manager_.GetSessions()) {
            const auto id = session.SourceAppUserModelId();
            if (_wcsicmp(id.c_str(), sourceId_.c_str()) != 0) continue;
            if (session.GetPlaybackInfo().PlaybackStatus() == Status::Playing) return session;
            selected = session;
        }
        return selected;
    }

public:
    SessionPlayer(std::wstring name, std::wstring sourceId, std::unique_ptr<DesktopLyrics> lyrics)
        : name_(std::move(name)), sourceId_(std::move(sourceId)), lyrics_(std::move(lyrics)) {}

    State read() override {
        State s;
        s.player = name_;
        try {
            auto session = findSession();
            if (session) {
                auto info = session.GetPlaybackInfo();
                auto keys = info.Controls();
                s.playing = info.PlaybackStatus() == Status::Playing;
                s.transport = {keys.IsPreviousEnabled(),
                    keys.IsPlayPauseToggleEnabled() ||
                        (s.playing ? keys.IsPauseEnabled() : keys.IsPlayEnabled()),
                    keys.IsNextEnabled()};
                auto track = awaitResult(session.TryGetMediaPropertiesAsync());
                if (track) {
                    s.title = track.Title();
                    s.artist = track.Artist();
                    if (s.artist.empty()) s.artist = track.AlbumArtist();
                }
            } else {
                s.notice = L"请先在 " + name_ + L" 播放一首歌，并启用系统媒体控制";
            }
        } catch (const winrt::hresult_error&) {
            manager_ = nullptr;
            s.notice = L"暂时无法读取系统媒体会话";
        }
        if (lyrics_) s.lyrics = lyrics_->read();
        return s;
    }

    bool perform(Action action) override {
        if (action == Action::lyrics) return lyrics_ && lyrics_->toggle();
        auto session = findSession();
        if (!session) return false;
        auto info = session.GetPlaybackInfo();
        auto keys = info.Controls();
        switch (action) {
        case Action::previous:
            return keys.IsPreviousEnabled() && awaitResult(session.TrySkipPreviousAsync());
        case Action::next:
            return keys.IsNextEnabled() && awaitResult(session.TrySkipNextAsync());
        case Action::toggle:
            if (keys.IsPlayPauseToggleEnabled()) return awaitResult(session.TryTogglePlayPauseAsync());
            if (info.PlaybackStatus() == Status::Playing)
                return keys.IsPauseEnabled() && awaitResult(session.TryPauseAsync());
            return keys.IsPlayEnabled() && awaitResult(session.TryPlayAsync());
        default: return false;
        }
    }
};
}

std::unique_ptr<Player> makeSessionPlayer(std::wstring name, std::wstring sourceId,
                                          std::unique_ptr<DesktopLyrics> lyrics) {
    return std::make_unique<SessionPlayer>(std::move(name), std::move(sourceId), std::move(lyrics));
}
}
