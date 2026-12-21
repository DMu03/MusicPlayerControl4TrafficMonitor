#include "qq_lyrics.h"
#include <oleacc.h>
#include <winrt/base.h>
#include <cwchar>
#include <string_view>

namespace music {
namespace {
using Object = winrt::com_ptr<IAccessible>;
using Path = std::vector<long>;

struct WindowSearch {
    DWORD pid{};
    wchar_t title[512]{};
    HWND match{};
};

bool belongsTo(HWND h, DWORD pid) {
    DWORD owner{};
    GetWindowThreadProcessId(h, &owner);
    return owner && owner == pid;
}

BOOL CALLBACK matchWindow(HWND h, LPARAM data) {
    auto& search = *reinterpret_cast<WindowSearch*>(data);
    if (!belongsTo(h, search.pid)) return TRUE;
    wchar_t type[64]{}, title[512]{};
    GetClassNameW(h, type, 64);
    if (wcscmp(type, L"TXGuiFoundation") || !GetWindowTextW(h, title, 512)) return TRUE;
    if (wcscmp(title, search.title)) return TRUE;
    search.match = h;
    return FALSE;
}

HWND mainWindow(HWND previous) {
    auto daemon = FindWindowW(L"QQMusic_Daemon_Wnd", nullptr);
    WindowSearch search;
    if (!daemon || !GetWindowThreadProcessId(daemon, &search.pid)) return nullptr;
    if (previous && belongsTo(previous, search.pid)) {
        wchar_t type[64]{};
        GetClassNameW(previous, type, 64);
        if (!wcscmp(type, L"TXGuiFoundation")) return previous;
    }
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, search.pid);
    if (!process) return nullptr;
    wchar_t file[1024]{};
    DWORD len = 1024;
    const bool ok = QueryFullProcessImageNameW(process, 0, file, &len);
    CloseHandle(process);
    const auto name = wcsrchr(file, L'\\');
    if (!ok || !name || _wcsicmp(name + 1, L"QQMusic.exe")) return nullptr;
    if (GetWindowTextW(daemon, search.title, 512)) EnumWindows(matchWindow, LPARAM(&search));
    return search.match;
}

struct Children {
    VARIANT values[48]{};
    long count{};
    explicit Children(IAccessible* parent) {
        long n{};
        if (FAILED(parent->get_accChildCount(&n)) || n < 1 || n > 48) return;
        if (FAILED(AccessibleChildren(parent, 0, n, values, &count))) count = 0;
    }
    ~Children() {
        for (auto& value : values) VariantClear(&value);
    }
};

struct Node {
    Object object;
    long child{CHILDID_SELF};

    Node at(const VARIANT& v) const {
        Node result;
        if (v.vt == VT_I4 && v.lVal > 0) return {object, v.lVal};
        if (v.vt == VT_DISPATCH && v.pdispVal)
            v.pdispVal->QueryInterface(IID_PPV_ARGS(result.object.put()));
        return result;
    }

    bool button(POINT& center, Lyrics& state) const {
        VARIANT id{};
        id.vt = VT_I4;
        id.lVal = child;
        BSTR label{};
        if (FAILED(object->get_accName(id, &label)) || !label) return false;
        const std::wstring_view text(label);
        const bool off = text == L"打开歌词" || text == L"开启桌面歌词" || text == L"開啟歌詞";
        const bool on = text == L"关闭歌词" || text == L"关闭桌面歌词" || text == L"關閉歌詞";
        SysFreeString(label);
        if (!off && !on) return false;
        VARIANT role{}, flags{};
        bool usable = SUCCEEDED(object->get_accRole(id, &role)) && role.vt == VT_I4 &&
            role.lVal == ROLE_SYSTEM_PUSHBUTTON && SUCCEEDED(object->get_accState(id, &flags)) &&
            flags.vt == VT_I4 && !(flags.lVal & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_UNAVAILABLE));
        VariantClear(&role);
        VariantClear(&flags);
        long x{}, y{}, w{}, h{};
        if (!usable || FAILED(object->accLocation(&x, &y, &w, &h, id)) ||
            w < 5 || h < 5 || w > 256 || h > 256) return false;
        center = {x + w/2, y + h/2};
        // Verify that the named child actually occupies the proposed click point.
        if (child != CHILDID_SELF) {
            VARIANT hit{};
            bool correct = SUCCEEDED(object->accHitTest(center.x, center.y, &hit)) &&
                hit.vt == VT_I4 && hit.lVal == child;
            VariantClear(&hit);
            if (!correct) return false;
        }
        state = on ? Lyrics::on : Lyrics::off;
        return true;
    }
};

// Only cache indices. QQ Music can rebuild its accessibility tree between frames.
bool follow(Node node, const Path& path, POINT& p, Lyrics& state) {
    for (long i : path) {
        if (node.child != CHILDID_SELF) return false;
        Children children(node.object.get());
        if (i < 0 || i >= children.count) return false;
        node = node.at(children.values[i]);
        if (!node.object) return false;
    }
    return node.button(p, state);
}

bool search(const Node& node, Path& path, int& budget, POINT& p, Lyrics& state) {
    if (--budget < 0 || path.size() > 10) return false;
    if (node.button(p, state)) return true;
    if (node.child != CHILDID_SELF) return false;
    Children children(node.object.get());
    for (long i = 0; i < children.count && budget > 0; ++i) {
        auto next = node.at(children.values[i]);
        if (!next.object) continue;
        path.push_back(i);
        if (search(next, path, budget, p, state)) return true;
        path.pop_back();
    }
    return false;
}
}

QQLyrics::Button QQLyrics::locate() {
    window_ = mainWindow(window_);
    if (!window_ || IsHungAppWindow(window_)) return {};
    Node root;
    if (FAILED(AccessibleObjectFromWindow(window_, static_cast<DWORD>(OBJID_CLIENT), IID_IAccessible,
            root.object.put_void())) || !root.object) return {};
    Button b{window_};
    if (!follow(root, path_, b.center, b.state)) {
        Path discovered;
        int budget = 260;
        if (!search(root, discovered, budget, b.center, b.state)) {
            window_ = nullptr;
            return {};
        }
        path_ = std::move(discovered);
    }
    if (!ScreenToClient(window_, &b.center) || b.center.x < 0 || b.center.y < 0 ||
        b.center.x > 32767 || b.center.y > 32767) return {};
    return b;
}

Lyrics QQLyrics::read() {
    if (GetTickCount64() < retryAt_) return Lyrics::unavailable;
    auto state = locate().state;
    if (state == Lyrics::unavailable) retryAt_ = GetTickCount64() + 4000;
    return state;
}

bool QQLyrics::toggle() {
    // The QQ Music MSAA button returns E_NOTIMPL for accDoDefaultAction.
    // Only send to its owning client area. Never synthesize global mouse input.
    auto b = locate();
    if (!b.window || b.state == Lyrics::unavailable) return false;
    const LPARAM point = MAKELPARAM(b.center.x, b.center.y);
    if (!PostMessageW(b.window, WM_MOUSEMOVE, 0, point) ||
        !PostMessageW(b.window, WM_LBUTTONDOWN, MK_LBUTTON, point) ||
        !PostMessageW(b.window, WM_LBUTTONUP, 0, point)) return false;
    for (int i = 0; i < 5; ++i) {
        Sleep(100);
        auto after = locate();
        if (after.window == b.window && after.state != Lyrics::unavailable &&
            after.state != b.state) return true;
    }
    return false;
}
}
