#include "PluginInterface.h"
#include "engine.h"
#include "layout.h"
#include "scroll.h"
#include <cwchar>
#include <string>

namespace music {
namespace {
constexpr const wchar_t* commands[] = {L"上一首", L"播放 / 暂停", L"下一首", L"桌面歌词"};
constexpr int commandCount = static_cast<int>(std::size(commands));

std::wstring caption(State const& s) {
    if (s.title.empty()) return s.player.empty() ? L"音乐控制" : s.player;
    return s.artist.empty() ? s.title : s.title + L"  ·  " + s.artist;
}

COLORREF blend(COLORREF a, COLORREF b) {
    return RGB((GetRValue(a)+GetRValue(b))/2, (GetGValue(a)+GetGValue(b))/2,
               (GetBValue(a)+GetBValue(b))/2);
}

// TrafficMonitor draws on an off-screen DC. Identify only the taskbar dialog
// owned by this host, never the shell window or another instance.
bool isTaskbar(HWND h) {
    DWORD pid{};
    if (!h || !GetWindowThreadProcessId(h,&pid) || pid!=GetCurrentProcessId()) return false;
    wchar_t name[64]{};
    GetWindowTextW(h,name,64);
    return wcscmp(name,L"TrafficMonitorTaskbarWindow")==0;
}

HWND taskbarWindow() {
    auto match=[](HWND h,LPARAM data)->BOOL {
        if (!isTaskbar(h)) return TRUE;
        *reinterpret_cast<HWND*>(data)=h;
        return FALSE;
    };
    HWND result{};
    for (auto type : {L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd"}) {
        HWND shell{};
        while ((shell=FindWindowExW(nullptr,shell,type,nullptr))!=nullptr) {
            EnumChildWindows(shell,match,reinterpret_cast<LPARAM>(&result));
            if (result) return result;
        }
    }
    EnumThreadWindows(GetCurrentThreadId(),match,reinterpret_cast<LPARAM>(&result));
    return result;
}

void label(HDC dc, RECT rect, const wchar_t* text, COLORREF color,
           int pixels, const wchar_t* face, bool center = false, int weight = FW_NORMAL,
           Scroll* scroll=nullptr, int speed=0, ULONGLONG now=0) {
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;
    HFONT font = CreateFontW(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
    auto old = font ? SelectObject(dc, font) : nullptr;
    SetTextColor(dc, color);
    constexpr UINT style=DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER;
    RECT measured{};
    if (scroll) DrawTextW(dc,text,-1,&measured,style|DT_CALCRECT);
    int overflow=measured.right-(rect.right-rect.left);
    if (scroll && overflow>0) {
        int saved=SaveDC(dc);
        if (saved) {
            IntersectClipRect(dc,rect.left,rect.top,rect.right,rect.bottom);
            rect.left-=scroll->offset(overflow,speed,now);
            rect.right=rect.left+measured.right+1;
            DrawTextW(dc,text,-1,&rect,style);
            RestoreDC(dc,saved);
        }
    } else {
        DrawTextW(dc,text,-1,&rect,style|(center ? DT_CENTER : DT_LEFT|DT_END_ELLIPSIS));
    }
    if (old) SelectObject(dc, old);
    if (font) DeleteObject(font);
}

void paint(HDC dc, Layout const& layout, State const& s, Options const& opt, COLORREF color, int dpi, bool dark, Scroll& animation) {
    const auto px = [dpi](int value) { return MulDiv(value, dpi, 96); };
    RECT text=layout.text;
    int height=layout.bounds.bottom-layout.bounds.top;
    const auto now=GetTickCount64();
    animation.begin(s.title,s.artist,now);
    auto scroll=opt.scroll ? &animation : nullptr;
    auto background = dark ? RGB(16,16,16) : RGB(249,249,249);
    auto disabled = blend(color, background);
    LOGFONTW lf{};
    GetObjectW(GetCurrentObject(dc, OBJ_FONT), sizeof(lf), &lf);
    auto face = lf.lfFaceName[0] && lf.lfCharSet != SYMBOL_CHARSET &&
        _wcsicmp(lf.lfFaceName,L"System") ? lf.lfFaceName : L"Microsoft YaHei UI";
    SetBkMode(dc, TRANSPARENT);
    if (opt.track && opt.artist && height >= px(30) && !s.title.empty() && !s.artist.empty()) {
        auto lower = text;
        lower.top = text.bottom = text.top + (height+1)/2;
        label(dc, text, s.title.c_str(), color, px(12), face, false, FW_SEMIBOLD, scroll,px(opt.speed),now);
        label(dc, lower, s.artist.c_str(), blend(color,disabled), px(11), face,false,FW_NORMAL,scroll,px(opt.speed),now);
    } else if (opt.track) {
        auto line = opt.artist || s.title.empty() ? caption(s) : s.title;
        label(dc, text, line.c_str(), color, (std::min)(px(12), height-2), face,false,FW_NORMAL,scroll,px(opt.speed),now);
    }
    const wchar_t* icons[] = {L"\uE892", s.playing ? L"\uE769" : L"\uE768", L"\uE893"};
    for (int i = 0; i < 3; ++i)
        label(dc, layout.button(i), icons[i], s.transport[i] ? color : disabled,
            (std::min)(height-2, px(i == 1 ? 14 : 12)), L"Segoe MDL2 Assets", true);
    if (!opt.buttons[3]) return;
    auto box=layout.button(3);
    int size=std::min(height-2,px(12));
    int cx=(box.left+box.right)/2, cy=(box.top+box.bottom)/2;
    int radius=std::min(height/2-1,size/2+px(1));
    int stroke=std::max(1,px(1));
    const int saved=SaveDC(dc);
    if (saved && s.lyrics==Lyrics::off) {
        // Cut a narrow channel through the glyph so the diagonal remains distinct.
        int pad=stroke+1;
        POINT band[]={{cx-radius-pad,cy+radius},{cx-radius+pad,cy+radius},
                      {cx+radius+pad,cy-radius},{cx+radius-pad,cy-radius}};
        if (auto region=CreatePolygonRgn(band,4,WINDING)) {
            ExtSelectClipRgn(dc,region,RGN_DIFF);
            DeleteObject(region);
        }
    }
    label(dc, box, L"词", s.lyrics==Lyrics::unavailable ? disabled : color,
          size,L"Microsoft YaHei UI",true,FW_SEMIBOLD);
    if (saved) RestoreDC(dc,saved);
    if (s.lyrics==Lyrics::off) {
        if (auto pen=CreatePen(PS_SOLID,stroke,color)) {
            auto old=SelectObject(dc,pen);
            MoveToEx(dc,cx-radius,cy+radius,nullptr);
            LineTo(dc,cx+radius+1,cy-radius-1);
            SelectObject(dc,old);
            DeleteObject(pen);
        }
    }
}

class Item final : public IPluginItem {
public:
    Engine engine;
    Settings settings;
    bool taskbar{};
    Layout areas[2];
    Scroll animations[2];
    HWND target{};
    ULONGLONG retryAt{};
    COLORREF color{CLR_INVALID};
    ITrafficMonitor* host{};

    const wchar_t* GetItemName() const override { return L"音乐控制"; }
    const wchar_t* GetItemId() const override { return L"MPC4TMPlayer"; }
    const wchar_t* GetItemLableText() const override { return L""; }
    const wchar_t* GetItemValueText() const override { return L""; }
    const wchar_t* GetItemValueSampleText() const override { return L""; }
    bool IsCustomDraw() const override { return true; }
    int GetItemWidth() const override { return settings.current.itemWidth(); }

    void DrawItem(void* context, int x, int y, int w, int h, bool dark) override {
        auto dc = static_cast<HDC>(context);
        auto& area = areas[taskbar];
        area = {};
        if (!dc || w < 20 || h < 5) return;
        int dpi = host ? host->GetDPI(taskbar ? ITrafficMonitor::DPI_TASKBAR :
                                                ITrafficMonitor::DPI_MAIN_WND) : GetDeviceCaps(dc, LOGPIXELSX);
        if (dpi < 48 || dpi > 768) dpi = 96;
        area = Layout(x,y,w,h,dpi,settings.current);
        int saved = SaveDC(dc);
        if (!saved) return;
        IntersectClipRect(dc, x, y, x+w, y+h);
        try {
            paint(dc, area, engine.snapshot(), settings.current,
                color != CLR_INVALID ? color : dark ? RGB(255,255,255) : RGB(0,0,0), dpi, dark, animations[taskbar]);
            if (taskbar && animations[1].delay) {
                if (!isTaskbar(target) && GetTickCount64()>=retryAt) {
                    target=taskbarWindow();
                    retryAt=GetTickCount64()+3000;
                }
                if (target && isTaskbar(target))
                    engine.nextFrame(target,area.text,animations[1].delay);
            }
        } catch (...) {}
        RestoreDC(dc, saved);
    }

    int OnMouseEvent(MouseEventType type, int x, int y, void*, int flags) override {
        if (type == MT_DBCLICKED) return 1;
        if (type != MT_LCLICKED) return 0;
        auto action = areas[(flags & MF_TASKBAR_WND) != 0].hit(x,y);
        if (!action) return 0;
        engine.request(action);
        return 1;
    }
};

class Plugin final : public ITMPlugin {
    Item item_;
public:
    IPluginItem* GetItem(int i) override { return i == 0 ? &item_ : nullptr; }
    void DataRequired() override { item_.engine.request(); }
    void OnInitialize(ITrafficMonitor* host) override {
        if (host && host->GetAPIVersion() >= 1) item_.host = host;
        DataRequired();
    }
    OptionReturn ShowOptionsDialog(void* parent) override {
        if (!item_.settings.edit(static_cast<HWND>(parent))) return OR_OPTION_UNCHANGED;
        item_.areas[0] = item_.areas[1] = Layout{};
        item_.animations[0].since=item_.animations[1].since=0;
        return OR_OPTION_CHANGED;
    }
    const wchar_t* GetInfo(PluginInfoIndex i) override {
        switch (i) {
        case TMI_NAME: return L"MusicPlayerControl4TrafficMonitor";
        case TMI_DESCRIPTION: return L"显示曲目和歌手，控制 QQ 音乐播放与桌面歌词";
        case TMI_VERSION: return L"0.3.1";
        default: return L"";
        }
    }
    void OnExtenedInfo(ExtendedInfoIndex i, const wchar_t* data) override {
        if (!data) return;
        if (i == EI_CONFIG_DIR) {
            try { item_.settings.load(data); } catch (...) {}
        }
        if (i == EI_DRAW_TASKBAR_WND) item_.taskbar = data[0] == L'1';
        if (i == EI_VALUE_TEXT_COLOR) item_.color = wcstoul(data,nullptr,10);
    }
    const wchar_t* GetTooltipInfo() override {
        try {
            thread_local std::wstring tip;
            auto s = item_.engine.snapshot();
            tip = caption(s);
            if (!s.title.empty()) tip += s.playing ? L"  ·  播放中" : L"  ·  已暂停";
            tip += s.lyrics == Lyrics::on ? L"\n桌面歌词已开启" :
                   s.lyrics == Lyrics::off ? L"\n桌面歌词已关闭" : L"\n桌面歌词不可用";
            if (!s.notice.empty()) tip += L"\n" + s.notice;
            return tip.c_str();
        } catch (...) { return L""; }
    }
    int GetCommandCount() override { return commandCount; }
    const wchar_t* GetCommandName(int i) override {
        return i >= 0 && i < commandCount ? commands[i] : L"";
    }
    void OnPluginCommand(int i, void*, void*) override {
        if (i >= 0 && i < commandCount) item_.engine.request(static_cast<Action>(i));
    }
    int IsCommandChecked(int i) override {
        try { return i == 3 && item_.engine.snapshot().lyrics == Lyrics::on; }
        catch (...) { return 0; }
    }
};
}
}

extern "C" __declspec(dllexport) ITMPlugin* TMPluginGetInstance() {
    static music::Plugin plugin;
    return &plugin;
}
