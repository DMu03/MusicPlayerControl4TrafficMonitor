#include <windows.h>
#include "PluginInterface.h"
#include "layout.h"
#include "resource.h"
#include "scroll.h"
#include <vector>
#include <shlobj.h>
#include <cwchar>
#include <cstdio>
#include <string>


using namespace music;
namespace {
void check(bool pass, const char* message) {
    if (!pass) { fprintf(stderr,"FAIL: %s\n",message); exit(1); }
}

void show(ITMPlugin* plugin) {
    auto text = plugin->GetTooltipInfo();
    char line[4096]{};
    WideCharToMultiByte(CP_UTF8,0,text,-1,line,sizeof(line),nullptr,nullptr);
    puts(line);
}

bool waitFor(ITMPlugin* plugin, const wchar_t* expected) {
    for (int i=0; i<100; ++i) {
        if (wcsstr(plugin->GetTooltipInfo(), expected)) return true;
        if (i % 12 == 11) plugin->DataRequired();
        Sleep(50);
    }
    show(plugin);
    return false;
}

void layoutTest() {
    for (int dpi : {96,120,144,192}) {
        Layout box(33,8,MulDiv(Options{}.width,dpi,96),32,dpi);
        check(!box.hit(33,12) && !box.hit(box.button(0).left-1,10), "text inert");
        check(!box.hit(box.button(0).left,7) && !box.hit(box.bounds.right,8), "outside inert");
        for (int i=0; i<4; ++i) {
            auto rect = box.button(i);
            check(box.hit(rect.left,rect.top)==Action(i) &&
                  box.hit(rect.right-1,rect.bottom-1)==Action(i), "hit target");
        }
    }
    for (int mask=0;mask<16;++mask) {
        Options o;
        for (int i=0;i<4;++i) o.buttons[i]=(mask & (1<<i))!=0;
        for (bool track : {true,false}) {
            o.track=track;
            check(o.valid()==(track || mask!=0),"empty layout blocked");
            if (!o.valid()) continue;
            for (int dpi : {96,120,144,192}) {
                int width=MulDiv(o.itemWidth(),dpi,96);
                Layout bar(7,9,width,17,dpi,o);
                int seen=0;
                for (int x=7;x<7+width;++x) {
                    if (auto hit=bar.hit(x,10)) seen |= 1<<static_cast<int>(*hit);
                }
                check(seen==mask,"only visible buttons clickable");
            }
        }
    }
    Options compact;
    compact.order={0,2,1,3,4};
    compact.buttonWidth=20;
    compact.width=350;
    check(compact.edgeGap()==12 && compact.trackWidth()==258,"compact control group");
    compact.width=124;
    check(compact.valid() && compact.trackWidth()==40 && compact.edgeGap()==4,"narrow legacy layout");
    compact.width=350;
    compact.order={0,2,4,1,3};
    check(compact.gap()==24 && compact.trackWidth()==246,"independent margins");
    compact.autoGap=false;
    for (int gap : {0,4,12,17,48}) {
        compact.manualGap=gap;
        for (int dpi : {96,120,144,192}) {
            Layout bar(0,0,MulDiv(350,dpi,96),32,dpi,compact);
            auto left=bar.text.left-bar.button(2).right;
            auto right=bar.button(1).left-bar.text.right;
            check(abs(left-right)<=1 && abs(left-MulDiv(gap,dpi,96))<=1,"manual margins");
            if (gap) check(!bar.hit(bar.text.left-1,6) && !bar.hit(bar.text.right,6),"gap inert");
        }
    }
    compact.buttons={false,false,true,false};
    check(compact.gap()==48,"one visible side");
    compact.track=false;
    check(compact.gap()==0 && compact.itemWidth()==20,"compact mode skips gap");
    Options ordered;
    ordered.fixedTrack=true;
    ordered.width=105;
    ordered.order={0,1,2,3,4};
    int checked=0;
    do {
        for (int mask=0;mask<16;++mask) {
            for (int i=0;i<4;++i) ordered.buttons[i]=(mask&(1<<i))!=0;
            for (int dpi : {96,120,144,192}) {
                Layout bar(7,9,MulDiv(ordered.itemWidth(),dpi,96),24,dpi,ordered);
                int right=7;
                for (auto id : ordered.order) {
                    if (id!=Options::text && !ordered.buttons[id]) continue;
                    auto r=id==Options::text ? bar.text : bar.button(id);
                    check(r.left>=right && r.right>r.left && r.right<=bar.bounds.right,"ordered blocks");
                    auto hit=bar.hit((r.left+r.right)/2,10);
                    if (id==Options::text) {
                        check(!hit && abs((r.right-r.left)-MulDiv(105,dpi,96))<=1,"fixed title");
                    } else check(hit==Action(id),"reordered click");
                    right=r.right;
                }
                ++checked;
            }
        }
    } while (std::next_permutation(ordered.order.begin(),ordered.order.end()));
    check(checked==7680,"all permutations");
    ordered.order={1,1,2,3,4};
    check(!ordered.valid(),"duplicate ID");
    Scroll s;
    s.begin(L"A",L"B",1000);
    check(s.offset(0,20,1000)==0 && !s.delay,"short text idle");
    check(s.offset(40,20,1200)==0 && s.offset(40,20,3400)==20 &&
          s.offset(40,20,4600)==40 && s.offset(40,20,6800)==20 &&
          s.offset(40,20,7800)==0,"marquee cycle");
    s.begin(L"C",L"B",8200);
    check(s.offset(40,20,8200)==0,"new song starts at left");
    puts("Layout: 7680 cases and marquee passed");
    State empty;
    check(!empty.can(Action::lyrics) && !empty.can(Action::next), "unavailable controls");
}

enum class Step { cancel, save, verify, reset };
Step step;

void CALLBACK actOnOptions(HWND,UINT,UINT_PTR timer,DWORD) {
    KillTimer(nullptr,timer);
    auto dlg=GetActiveWindow();
    if (!dlg || !GetDlgItem(dlg,IDC_WIDTH)) {
        dlg=nullptr;
        EnumThreadWindows(GetCurrentThreadId(),[](HWND h,LPARAM param)->BOOL {
            if (!GetDlgItem(h,IDC_WIDTH)) return TRUE;
            *reinterpret_cast<HWND*>(param)=h;
            return FALSE;
        },reinterpret_cast<LPARAM>(&dlg));
    }
    check(dlg && GetDlgItem(dlg,IDC_LYRICS),"native options dialog");
    auto press=[dlg](int id){ SendDlgItemMessageW(dlg,id,BM_CLICK,0,0); };
    if (step==Step::cancel || step==Step::save) {
        check(GetDlgItemInt(dlg,IDC_WIDTH,nullptr,FALSE)==248,"initial width");
        SetDlgItemInt(dlg,IDC_WIDTH,12,FALSE);
        check(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),"block short layout");
        SetDlgItemInt(dlg,IDC_WIDTH,206,FALSE);
        SetDlgItemInt(dlg,IDC_BUTTON_WIDTH,28,FALSE);
        check(IsDlgButtonChecked(dlg,IDC_AUTO_GAP) &&
              GetDlgItemInt(dlg,IDC_GAP_VALUE,nullptr,FALSE)==16,"automatic button spacing");
        press(IDC_AUTO_GAP);
        SetDlgItemInt(dlg,IDC_GAP,49,FALSE);
        check(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),"reject excessive gap");
        SetDlgItemInt(dlg,IDC_GAP,14,FALSE);
        press(IDC_PREV);
        press(IDC_NEXT);
        press(IDC_ARTIST);
        for (int i=0;i<4;++i) press(IDC_DOWN);
        SendDlgItemMessageW(dlg,IDC_WIDTH_MODE,CB_SETCURSEL,1,0);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(IDC_WIDTH_MODE,CBN_SELCHANGE),0);
        check(GetDlgItemInt(dlg,IDC_WIDTH,nullptr,FALSE)==136,"width conversion");
        SetDlgItemInt(dlg,IDC_SPEED,42,FALSE);
        press(IDC_SCROLL);
    } else if (step==Step::verify) {
        check(GetDlgItemInt(dlg,IDC_WIDTH,nullptr,FALSE)==136 &&
              SendDlgItemMessageW(dlg,IDC_ORDER,LB_GETITEMDATA,4,0)==Options::text &&
              SendDlgItemMessageW(dlg,IDC_WIDTH_MODE,CB_GETCURSEL,0,0)==1 &&
              GetDlgItemInt(dlg,IDC_SPEED,nullptr,FALSE)==42 &&
              !IsDlgButtonChecked(dlg,IDC_AUTO_GAP) &&
              GetDlgItemInt(dlg,IDC_GAP,nullptr,FALSE)==14 &&
              !IsDlgButtonChecked(dlg,IDC_SCROLL) &&
              GetDlgItemInt(dlg,IDC_BUTTON_WIDTH,nullptr,FALSE)==28 &&
              !IsDlgButtonChecked(dlg,IDC_PREV) && !IsDlgButtonChecked(dlg,IDC_NEXT) &&
              !IsDlgButtonChecked(dlg,IDC_ARTIST),"persisted controls");
        press(IDC_TRACK);
        check(!IsWindowEnabled(GetDlgItem(dlg,IDC_WIDTH)),"compact width");
        press(IDC_PLAY);
        press(IDC_LYRICS);
        check(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),"cannot hide all");
        press(IDC_LYRICS);
    } else {
        press(IDC_RESET);
    }
    press(step==Step::cancel ? IDCANCEL : IDOK);
}

void draw(ITMPlugin*,IPluginItem*,bool,const char*);

void optionsTest(ITMPlugin* plugin,IPluginItem* item) {
    wchar_t temp[MAX_PATH]{}, dir[MAX_PATH]{}, local[MAX_PATH]{};
    check(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"mpc",0,dir),"test location");
    check(DeleteFileW(dir) && CreateDirectoryW(dir,nullptr),"isolated directory");
    std::wstring path=std::wstring(dir)+L"\\MusicPlayerControl.ini";
    check(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)),
          "local path");
    if (GetFileAttributesW((std::wstring(local)+L"\\MusicPlayerControl.ini").c_str())!=INVALID_FILE_ATTRIBUTES) {
        puts("Skipping options test to protect an existing user override.");
        RemoveDirectoryW(dir);
        return;
    }
    for (Step action : {Step::cancel,Step::save,Step::verify,Step::reset}) {
        step=action;
        plugin->OnExtenedInfo(ITMPlugin::EI_CONFIG_DIR,dir);
        check(SetTimer(nullptr,0,70,actOnOptions)!=0,"options timer");
        auto result=plugin->ShowOptionsDialog(nullptr);
        check(result==(step==Step::cancel ? ITMPlugin::OR_OPTION_UNCHANGED :
              ITMPlugin::OR_OPTION_CHANGED),"options return");
        check(item->GetItemWidth()==(step==Step::save ? 206 : step==Step::verify ? 28 : 248),
              "updated width");
    }
    // The order is stored as a leading 1 followed by five stable IDs.
    check(WritePrivateProfileStringW(L"Display",L"Order",L"101234",path.c_str()),"buttons first");
    plugin->OnExtenedInfo(ITMPlugin::EI_CONFIG_DIR,dir);
    draw(plugin,item,false,nullptr);
    Options first;
    first.order={0,1,2,3,4};
    auto lyric=Layout(26,6,248,36,GetDpiForSystem(),first).button(3);
    check(item->OnMouseEvent(IPluginItem::MT_LCLICKED,(lyric.left+lyric.right)/2,22,nullptr,IPluginItem::MF_TASKBAR_WND)==1,
          "lyrics before track");
    check(waitFor(plugin,L"桌面歌词已开启"),"moved lyrics button");
    draw(plugin,item,true,"preview-on.bmp");
    plugin->OnPluginCommand(3,nullptr,nullptr);
    check(waitFor(plugin,L"桌面歌词已关闭"),"restore lyrics");
    check(WritePrivateProfileStringW(L"Display",L"Order",nullptr,path.c_str()),"legacy config");
    plugin->OnExtenedInfo(ITMPlugin::EI_CONFIG_DIR,dir);
    check(DeleteFileW(path.c_str()) && RemoveDirectoryW(dir),"remove test config");
    puts("Options: cancel, save, reload, compact mode and reset passed");
}

void draw(ITMPlugin* plugin, IPluginItem* item, bool preview, const char* file="preview.bmp") {
    constexpr int w=300, h=96;
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
    void* bits{};
    auto dc = CreateCompatibleDC(nullptr);
    auto bitmap = CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    check(dc && bitmap,"create render target");
    auto old = SelectObject(dc,bitmap);
    RECT top{0,0,w,48}, bottom{0,48,w,h};
    SetDCBrushColor(dc,RGB(22,25,29));
    auto brush=static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    FillRect(dc,&top,brush);
    SetDCBrushColor(dc,RGB(245,246,248));
    FillRect(dc,&bottom,brush);
    auto original=GetTextColor(dc);
    plugin->OnExtenedInfo(ITMPlugin::EI_DRAW_TASKBAR_WND,L"0");
    plugin->OnExtenedInfo(ITMPlugin::EI_VALUE_TEXT_COLOR,L"1315860");
    item->DrawItem(dc,26,62,248,18,false);
    plugin->OnExtenedInfo(ITMPlugin::EI_DRAW_TASKBAR_WND,L"1");
    plugin->OnExtenedInfo(ITMPlugin::EI_VALUE_TEXT_COLOR,L"16777215");
    item->DrawItem(dc,26,6,248,36,true);
    GdiFlush();
    check(GetTextColor(dc)==original,"restore device context");
    if (preview) {
        FILE* f{};
        check(fopen_s(&f,file,"wb")==0, "preview output");
        BITMAPFILEHEADER header{};
        header.bfType=0x4D42;
        header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);
        header.bfSize=header.bfOffBits+w*h*4;
        fwrite(&header,sizeof(header),1,f);
        fwrite(&info.bmiHeader,sizeof(BITMAPINFOHEADER),1,f);
        fwrite(bits,4,w*h,f);
        fclose(f);
    }
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
}
void scrollTest(ITMPlugin* plugin,IPluginItem* item) {
    // Off-screen stand-in for the host's taskbar dialog.
    auto window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",
        L"TrafficMonitorTaskbarWindow",WS_POPUP,-30000,-30000,240,40,
        nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    check(window!=nullptr,"test window");
    ShowWindow(window,SW_SHOWNOACTIVATE);
    ValidateRect(window,nullptr);
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),240,-40,1,32,BI_RGB};
    void* pixels{};
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    check(dc && bmp && pixels,"scroll surface");
    auto old=SelectObject(dc,bmp);
    plugin->OnExtenedInfo(ITMPlugin::EI_DRAW_TASKBAR_WND,L"1");
    auto frame=[&] {
        PatBlt(dc,0,0,240,40,BLACKNESS);
        item->DrawItem(dc,0,0,136,18,true);
        GdiFlush();
        auto ptr=static_cast<DWORD*>(pixels);
        return std::vector<DWORD>(ptr,ptr+240*40);
    };
    auto first=frame();
    for (int i=0;i<60 && !GetUpdateRect(window,nullptr,FALSE);++i) Sleep(40);
    RECT dirty{};
    check(GetUpdateRect(window,&dirty,FALSE)!=0 && dirty.right<=136,"targeted frame request");
    Sleep(380);
    auto second=frame();
    check(first!=second,"long track moves");
    for (int y=0;y<18;++y) for (int x=dirty.right;x<240;++x)
        check(first[y*240+x]==second[y*240+x],"stationary buttons");
    SelectObject(dc,old);
    DeleteObject(bmp);
    DeleteDC(dc);
    DestroyWindow(window);
    puts("Scroll: frame requests, clipping and stationary controls passed");
}
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    layoutTest();
    std::wstring mode = argc>1 ? argv[1] : L"--mock";
    bool fake = mode==L"--mock";
    check(fake || mode==L"--read" || mode==L"--lyrics" || mode==L"--transport", "unknown mode");
    auto dll = LoadLibraryW(fake ? L".\\Fake.dll" : L".\\MusicPlayerControl.dll");
    check(dll!=nullptr,"load DLL");
    auto get = reinterpret_cast<ITMPlugin*(*)()>(GetProcAddress(dll,"TMPluginGetInstance"));
    check(get!=nullptr,"entry");
    auto plugin=get();
    check(plugin && plugin==get() && plugin->GetAPIVersion()==7, "API");
    check(!plugin->GetItem(-1) && !plugin->GetItem(1),"bounds");
    auto item=plugin->GetItem(0);
    check(item && item->IsCustomDraw() && item->GetItemWidth()==248, "display item");
    const wchar_t* id=item->GetItemId();
    check(id && *id && wcsspn(id,L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
          == wcslen(id),"alphanumeric item ID");
    check(plugin->GetCommandCount()==4 && !*plugin->GetCommandName(4), "commands");
    plugin->OnInitialize(nullptr);
    check(waitFor(plugin, fake ? L"Various Artists" : L"桌面歌词已"),"initial snapshot");
    show(plugin);
    if (fake) optionsTest(plugin,item);
    draw(plugin,item,true);
    int flag=IPluginItem::MF_TASKBAR_WND;
    int dpi = GetDpiForSystem();
    auto click=[&](int index) {
        auto bar=Layout(26,6,248,36,dpi);
        auto b=bar.button(index);
        check(item->OnMouseEvent(IPluginItem::MT_LCLICKED,(b.left+b.right)/2,20,nullptr,flag)==1,
              "button click");
    };
    check(item->OnMouseEvent(IPluginItem::MT_RCLICKED,260,20,nullptr,flag)==0,"host menu");
    check(item->OnMouseEvent(IPluginItem::MT_LCLICKED,28,20,nullptr,flag)==0,"inert caption");
    if (fake) {
        click(0); check(waitFor(plugin,L"Previous"),"previous");
        click(2); check(waitFor(plugin,L"Next"),"next");
        click(1); check(waitFor(plugin,L"播放中"),"play");
        plugin->OnPluginCommand(1,nullptr,nullptr);
        check(waitFor(plugin,L"已暂停"),"pause menu");
    }
    if (mode==L"--transport") {
        auto track = [&]() {
            std::wstring s=plugin->GetTooltipInfo();
            s.resize(s.find(L'\n') == s.npos ? s.size() : s.find(L'\n'));
            auto split=s.rfind(L"  ·  ");
            return s.substr(0,split);
        };
        auto change = [&](int button) {
            const auto old=track();
            click(button);
            for (int i=0;i<50;++i) {
                Sleep(100);
                if (i%6==5) plugin->DataRequired();
                if (track()!=old && wcsstr(plugin->GetTooltipInfo(),L"播放中")) {
                    show(plugin);
                    return true;
                }
            }
            show(plugin);
            return false;
        };
        check(wcsstr(plugin->GetTooltipInfo(),L"已暂停")!=nullptr, "start with paused player");
        const auto original=track();
        click(1);
        bool started=waitFor(plugin,L"播放中");
        show(plugin);
        bool next=started && change(2);
        bool previous=next && change(0);
        if (wcsstr(plugin->GetTooltipInfo(),L"播放中")) click(1);
        bool stopped=waitFor(plugin,L"已暂停");
        show(plugin);
        printf("play=%d next=%d previous=%d paused=%d original_track=%d\n",
               started,next,previous,stopped,track()==original);
        check(started && next && previous && stopped, "live playback");
    }
    if (fake || mode==L"--lyrics") {
        int before=plugin->IsCommandChecked(3);
        click(3);
        check(waitFor(plugin,before?L"桌面歌词已关闭":L"桌面歌词已开启"), "lyrics change");
        show(plugin);
        plugin->OnPluginCommand(3,nullptr,nullptr);
        check(waitFor(plugin,before?L"桌面歌词已开启":L"桌面歌词已关闭"), "lyrics restore");
        show(plugin);
    }
    if (fake) scrollTest(plugin,item);
    check(FreeLibrary(dll)!=0, "release host reference");
    if (fake) {
        for (int i=0; i<180 && GetModuleHandleW(L"Fake.dll"); ++i) Sleep(100);
        check(!GetModuleHandleW(L"Fake.dll"), "idle worker unload");
    }
    puts("PASS");
}
