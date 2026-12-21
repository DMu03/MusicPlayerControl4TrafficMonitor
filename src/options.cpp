#include "options.h"
#include "resource.h"
#include <shlobj.h>
#include <cwchar>

namespace music {
namespace {
constexpr wchar_t fileName[] = L"MusicPlayerControl.ini";
constexpr const wchar_t* buttonKeys[] = {L"Previous",L"PlayPause",L"Next",L"Lyrics"};

std::wstring fileIn(std::wstring dir) {
    if (dir.empty()) return {};
    if (dir.back() != L'\\' && dir.back() != L'/') dir += L'\\';
    return dir + fileName;
}

bool exists(const std::wstring& path) {
    return !path.empty() && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

int orderCode(const Options::Order& order) {
    int code=1;
    for (int id : order) code=code*10+id;
    return code;
}

Options readOptions(const std::wstring& path) {
    Options o;
    auto value = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(L"Display",key,fallback,path.c_str()));
    };
    int code=value(L"Order",orderCode(o.order));
    for (int i=4;i>=0;--i) { o.order[i]=code%10; code/=10; }
    o.fixedTrack=value(L"FixedTrack",0)!=0;
    o.scroll=value(L"Scroll",1)!=0;
    o.autoGap=value(L"AutoGap",1)!=0;
    o.manualGap=value(L"Gap",o.manualGap);
    o.speed=value(L"Speed",o.speed);
    o.width = value(L"Width",o.width);
    o.buttonWidth = value(L"ButtonWidth",o.buttonWidth);
    o.track = value(L"Track",1)!=0;
    o.artist = value(L"Artist",1)!=0;
    for (int i=0; i<4; ++i) o.buttons[i] = value(buttonKeys[i],1)!=0;
    return o.valid() ? o : Options{};
}

bool writeOptions(const std::wstring& path, const Options& o) {
    if (path.empty()) return false;
    std::wstring section;
    auto add = [&](const wchar_t* name, int v) {
        section += name;
        section += L'=';
        section += std::to_wstring(v);
        section.push_back(L'\0');
    };
    add(L"Order",orderCode(o.order));
    add(L"FixedTrack",o.fixedTrack);
    add(L"Scroll",o.scroll);
    add(L"AutoGap",o.autoGap);
    add(L"Gap",o.manualGap);
    add(L"Speed",o.speed);
    add(L"Width",o.width);
    add(L"ButtonWidth",o.buttonWidth);
    add(L"Track",o.track);
    add(L"Artist",o.artist);
    for (int i=0; i<4; ++i) add(buttonKeys[i],o.buttons[i]);
    return WritePrivateProfileSectionW(L"Display", section.c_str(), path.c_str()) &&
           readOptions(path)==o;
}

void showOrder(HWND dlg, const Options::Order& order, int selected) {
    constexpr const wchar_t* names[]={L"上一首",L"播放 / 暂停",L"下一首",L"桌面歌词",L"曲目信息"};
    HWND list=GetDlgItem(dlg,IDC_ORDER);
    SendMessageW(list,LB_RESETCONTENT,0,0);
    for (int id : order) {
        auto row=SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(names[id]));
        SendMessageW(list,LB_SETITEMDATA,row,id);
    }
    SendMessageW(list,LB_SETCURSEL,selected,0);
}

Options readControls(HWND dlg) {
    Options o;
    auto checked = [dlg](int id) { return IsDlgButtonChecked(dlg,id)==BST_CHECKED; };
    for (int i=0;i<5;++i)
        o.order[i]=static_cast<int>(SendDlgItemMessageW(dlg,IDC_ORDER,LB_GETITEMDATA,i,0));
    o.fixedTrack=SendDlgItemMessageW(dlg,IDC_WIDTH_MODE,CB_GETCURSEL,0,0)==1;
    o.scroll=checked(IDC_SCROLL);
    o.autoGap=checked(IDC_AUTO_GAP);
    BOOL parsed=FALSE;
    o.manualGap=static_cast<int>(GetDlgItemInt(dlg,IDC_GAP,&parsed,FALSE));
    if (!parsed) o.manualGap=-1;
    o.speed=static_cast<int>(GetDlgItemInt(dlg,IDC_SPEED,nullptr,FALSE));
    o.track = checked(IDC_TRACK);
    o.artist = checked(IDC_ARTIST);
    for (int i=0; i<4; ++i) o.buttons[i]=checked(IDC_PREV+i);
    o.width = static_cast<int>(GetDlgItemInt(dlg,IDC_WIDTH,nullptr,FALSE));
    o.buttonWidth = static_cast<int>(GetDlgItemInt(dlg,IDC_BUTTON_WIDTH,nullptr,FALSE));
    if ((o.autoGap || !o.edges()) && (o.manualGap<0 || o.manualGap>48))
        o.manualGap=Options{}.manualGap;
    if (!o.track && o.width<40) o.width=o.fixedTrack ? 152 : 248;
    if ((!o.track || !o.scroll) && (o.speed<8 || o.speed>100)) o.speed=Options{}.speed;
    return o;
}

void update(HWND dlg) {
    auto o=readControls(dlg);
    auto enable=[dlg](int id,bool on){ EnableWindow(GetDlgItem(dlg,id),on); };
    int row=static_cast<int>(SendDlgItemMessageW(dlg,IDC_ORDER,LB_GETCURSEL,0,0));
    enable(IDC_UP,row>0);
    enable(IDC_DOWN,row>=0 && row<4);
    enable(IDC_ARTIST,o.track);
    enable(IDC_WIDTH,o.track);
    enable(IDC_WIDTH_MODE,o.track);
    enable(IDC_AUTO_GAP,o.edges()>0);
    const bool manual=o.edges()>0 && !o.autoGap;
    ShowWindow(GetDlgItem(dlg,IDC_GAP),manual ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(dlg,IDC_GAP_VALUE),manual ? SW_HIDE : SW_SHOWNA);
    if (!manual) SetDlgItemInt(dlg,IDC_GAP_VALUE,o.edgeGap(),FALSE);
    enable(IDC_SCROLL,o.track);
    enable(IDC_SPEED,o.track && o.scroll);
    enable(IDOK,o.valid());
    wchar_t hint[150]{};
    if (!o.count() && !o.track)
        wcscpy_s(hint,L"请至少保留曲目信息或一个按钮。");
    else if (o.buttonWidth<Options::minButton || o.buttonWidth>Options::maxButton)
        swprintf_s(hint,L"按钮宽度可设为 %d 至 %d 像素。",Options::minButton,Options::maxButton);
    else if (o.manualGap<0 || o.manualGap>48)
        wcscpy_s(hint,L"曲目与按钮间距可设为 0 至 48 像素。");
    else if (o.speed<8 || o.speed>100)
        wcscpy_s(hint,L"滚动速度可设为每秒 8 至 100 像素。");
    else if (!o.track)
        swprintf_s(hint,L"只显示按钮，总宽 %d 像素。",o.itemWidth());
    else if (o.width<o.minWidth() || o.width>Options::maxWidth)
        swprintf_s(hint,L"宽度可设为 %d 至 %d 像素。",o.minWidth(),Options::maxWidth);
    else if (!o.count())
        swprintf_s(hint,L"仅显示曲目，宽度 %d 像素。",o.itemWidth());
    else
        swprintf_s(hint,L"曲目 %d px，按钮 %d px，总宽 %d px。\n%s",
            o.trackWidth(),o.count()*o.buttonWidth,o.itemWidth(),
            o.edges()==2 ? L"曲目左右两侧分别保留相同的间距。" : L"实际大小跟随系统缩放。");
    SetDlgItemTextW(dlg,IDC_HINT,hint);
}

void fill(HWND dlg, const Options& o) {
    auto set=[dlg](int id,bool v){ CheckDlgButton(dlg,id,v ? BST_CHECKED : BST_UNCHECKED); };
    showOrder(dlg,o.order,0);
    SendDlgItemMessageW(dlg,IDC_WIDTH_MODE,CB_SETCURSEL,o.fixedTrack,0);
    set(IDC_AUTO_GAP,o.autoGap);
    SetDlgItemInt(dlg,IDC_GAP,o.manualGap,FALSE);
    set(IDC_SCROLL,o.scroll);
    SetDlgItemInt(dlg,IDC_SPEED,o.speed,FALSE);
    set(IDC_TRACK,o.track);
    set(IDC_ARTIST,o.artist);
    for (int i=0; i<4; ++i) set(IDC_PREV+i,o.buttons[i]);
    SetDlgItemInt(dlg,IDC_WIDTH,o.width,FALSE);
    SetDlgItemInt(dlg,IDC_BUTTON_WIDTH,o.buttonWidth,FALSE);
    update(dlg);
}

INT_PTR CALLBACK optionsProc(HWND dlg, UINT msg, WPARAM w, LPARAM l) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(dlg,DWLP_USER,l);
        SendDlgItemMessageW(dlg,IDC_WIDTH,EM_SETLIMITTEXT,3,0);
        SendDlgItemMessageW(dlg,IDC_BUTTON_WIDTH,EM_SETLIMITTEXT,2,0);
        SendDlgItemMessageW(dlg,IDC_GAP,EM_SETLIMITTEXT,2,0);
        SendDlgItemMessageW(dlg,IDC_SPEED,EM_SETLIMITTEXT,3,0);
        for (auto name : {L"固定总宽度",L"固定曲目宽度"})
            SendDlgItemMessageW(dlg,IDC_WIDTH_MODE,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
        fill(dlg,reinterpret_cast<Settings*>(l)->current);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    switch (LOWORD(w)) {
    case IDC_ORDER: if (HIWORD(w)==LBN_SELCHANGE) update(dlg); return TRUE;
    case IDC_UP:
    case IDC_DOWN: {
        int from=static_cast<int>(SendDlgItemMessageW(dlg,IDC_ORDER,LB_GETCURSEL,0,0));
        int to=from+(LOWORD(w)==IDC_UP ? -1 : 1);
        if (from>=0 && from<5 && to>=0 && to<5) {
            auto o=readControls(dlg);
            std::swap(o.order[from],o.order[to]);
            showOrder(dlg,o.order,to);
            update(dlg);
        }
        return TRUE;
    }
    case IDC_WIDTH_MODE:
        if (HIWORD(w)==CBN_SELCHANGE) {
            auto o=readControls(dlg);
            auto original=o;
            original.fixedTrack=!o.fixedTrack;
            const int width=o.fixedTrack ? original.trackWidth() : original.itemWidth();
            SetDlgItemInt(dlg,IDC_WIDTH,std::clamp(width,o.minWidth(),Options::maxWidth),FALSE);
            update(dlg);
        }
        return TRUE;
    case IDCANCEL: EndDialog(dlg,IDCANCEL); return TRUE;
    case IDC_RESET: fill(dlg,Options{}); return TRUE;
    case IDOK: {
        auto& cfg=*reinterpret_cast<Settings*>(GetWindowLongPtrW(dlg,DWLP_USER));
        auto o=readControls(dlg);
        if (!o.valid()) return TRUE;
        if (o==cfg.current) { EndDialog(dlg,IDCANCEL); return TRUE; }
        try {
            if (cfg.save(o)) { EndDialog(dlg,IDOK); return TRUE; }
        } catch (...) {}
        MessageBoxW(dlg,L"无法保存设置。请检查插件配置目录和本地应用数据目录的写入权限。",
                    L"音乐控制",MB_OK|MB_ICONWARNING);
        return TRUE;
    }
    default:
        if (HIWORD(w)==BN_CLICKED || HIWORD(w)==EN_CHANGE) update(dlg);
        return FALSE;
    }
}
}

void Settings::load(const wchar_t* dir) {
    hostFile_=fileIn(dir ? dir : L"");
    wchar_t local[MAX_PATH]{};
    localFile_.clear();
    if (SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))
        localFile_=fileIn(local);
    if (exists(localFile_)) current=readOptions(localFile_);
    else current=exists(hostFile_) ? readOptions(hostFile_) : Options{};
}

bool Settings::save(const Options& next) {
    if (!next.valid()) return false;
    if ((exists(localFile_) || !writeOptions(hostFile_,next)) && !writeOptions(localFile_,next))
        return false;
    current=next;
    return true;
}

bool Settings::edit(HWND parent) {
    HMODULE module{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&optionsProc),&module)) return false;
    auto result=DialogBoxParamW(module,MAKEINTRESOURCEW(IDD_OPTIONS),parent,optionsProc,
                                reinterpret_cast<LPARAM>(this));
    if (result==-1) MessageBoxW(parent,L"无法打开显示设置。",L"音乐控制",MB_OK|MB_ICONERROR);
    return result==IDOK;
}
}
