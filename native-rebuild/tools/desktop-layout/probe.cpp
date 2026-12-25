#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <exdisp.h>
#include <servprov.h>
#include <shlguid.h>
#include <wrl/client.h>
#include "right_layout.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using Microsoft::WRL::ComPtr;
using namespace desktop_layout_probe;
namespace {
constexpr std::size_t MaxItems = 4096;
constexpr UINT MaxPidlBytes = 65536;
constexpr DWORD Magic = 0x474c4450; // GLDP
struct PidlFree { void operator()(ITEMID_CHILD* item) const { CoTaskMemFree(item); } };
using Pidl = std::unique_ptr<ITEMID_CHILD, PidlFree>;
struct Item { Pidl id; Point position; };
struct Snapshot {
    DWORD flags = 0;
    FOLDERVIEWOPTIONS options = FVO_DEFAULT;
    Rect monitor{}, work{}, client{};
    Point spacing{};
    UINT dpi = 0;
    DWORD viewMode = 0;
    int iconSize = 0;
    std::vector<Item> items;
};
struct Desktop {
    ComPtr<IFolderView2> folder;
    ComPtr<IFolderViewOptions> options;
    HWND hwnd = nullptr;
};
bool OpenDesktop(Desktop& desktop) {
    ComPtr<IShellWindows> windows;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&windows)))) return false;
    VARIANT loc{}, empty{}; loc.vt = VT_I4; loc.lVal = CSIDL_DESKTOP;
    long shellHwnd = 0; ComPtr<IDispatch> dispatch;
    if (windows->FindWindowSW(&loc,&empty,SWC_DESKTOP,&shellHwnd,SWFO_NEEDDISPATCH,&dispatch) != S_OK || !dispatch)
        return false;
    ComPtr<IServiceProvider> service;
    ComPtr<IShellBrowser> browser;
    ComPtr<IShellView> view;
    if (FAILED(dispatch.As(&service)) || FAILED(service->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser))) ||
        FAILED(browser->QueryActiveShellView(&view)) || FAILED(view.As(&desktop.folder)) ||
        FAILED(view.As(&desktop.options)) || FAILED(view->GetWindow(&desktop.hwnd))) return false;
    DWORD shellPid = 0, viewPid = 0;
    return GetWindowThreadProcessId(GetShellWindow(),&shellPid) != 0 &&
           GetWindowThreadProcessId(desktop.hwnd,&viewPid) != 0 && shellPid == viewPid;
}
bool Capture(const Desktop& desktop, Snapshot& result, bool writeMode) {
    Snapshot next;
    POINT spacing{}, origin{};
    RECT client{};
    FOLDERVIEWMODE mode = FVM_AUTO;
    if (FAILED(desktop.folder->GetCurrentFolderFlags(&next.flags)) ||
        FAILED(desktop.options->GetFolderViewOptions(&next.options)) ||
        FAILED(desktop.folder->GetSpacing(&spacing)) ||
        FAILED(desktop.folder->GetViewModeAndIconSize(&mode,&next.iconSize)) ||
        !GetClientRect(desktop.hwnd,&client) || !ClientToScreen(desktop.hwnd,&origin)) return false;
    next.viewMode=static_cast<DWORD>(mode);
    next.spacing={spacing.x,spacing.y};
    next.client={origin.x,origin.y,origin.x+client.right,origin.y+client.bottom};
    next.dpi=GetDpiForWindow(desktop.hwnd);
    MONITORINFO monitor{sizeof(monitor)};
    if (!GetMonitorInfoW(MonitorFromWindow(desktop.hwnd,MONITOR_DEFAULTTOPRIMARY),&monitor)) return false;
    next.monitor={monitor.rcMonitor.left,monitor.rcMonitor.top,monitor.rcMonitor.right,monitor.rcMonitor.bottom};
    next.work={monitor.rcWork.left-origin.x,monitor.rcWork.top-origin.y,
               monitor.rcWork.right-origin.x,monitor.rcWork.bottom-origin.y};
    // The write experiment is intentionally scoped to a visible, manually
    // arranged single-monitor desktop with normal icons. No system-wide
    // setting, display mode or auto-arrange state gets changed.
    if (writeMode && (GetSystemMetrics(SM_CMONITORS)!=1 || !IsWindowVisible(desktop.hwnd) ||
        next.flags & FWF_AUTOARRANGE || desktop.folder->GetAutoArrange()!=S_FALSE ||
        next.viewMode!=FVM_ICON || next.dpi==0 || next.spacing.x<=0 || next.spacing.y<=0 ||
        next.work.left<0 || next.work.top<0 || next.work.right>client.right || next.work.bottom>client.bottom))
        return false;
    ComPtr<IEnumIDList> items;
    int count=0;
    if (FAILED(desktop.folder->ItemCount(SVGIO_ALLVIEW,&count)) || count<0 ||
        static_cast<std::size_t>(count)>MaxItems ||
        FAILED(desktop.folder->Items(SVGIO_ALLVIEW,IID_PPV_ARGS(&items))) || !items) return false;
    for (;;) {
        PITEMID_CHILD raw=nullptr;
        const HRESULT hr=items->Next(1,&raw,nullptr);
        Pidl id(reinterpret_cast<ITEMID_CHILD*>(static_cast<void*>(raw)));
        if (hr==S_FALSE) break;
        POINT p{};
        if (hr!=S_OK || !id || next.items.size()>=MaxItems || ILGetSize(id.get())>MaxPidlBytes ||
            FAILED(desktop.folder->GetItemPosition(id.get(),&p))) return false;
        if (std::any_of(next.items.begin(),next.items.end(),[&](const Item& other){return ILIsEqual(other.id.get(),id.get());})) return false;
        next.items.push_back({std::move(id),{p.x,p.y}});
    }
    if (next.items.size()!=static_cast<std::size_t>(count)) return false;
    result=std::move(next);
    return true;
}
bool SameGeometry(const Snapshot& a,const Snapshot& b) {
    return Same(a.monitor,b.monitor) && Same(a.work,b.work) && Same(a.client,b.client) &&
        Same(a.spacing,b.spacing) && a.dpi==b.dpi && a.viewMode==b.viewMode && a.iconSize==b.iconSize;
}
const Item* Find(const Snapshot& snapshot,const ITEMID_CHILD* id) {
    const auto match=std::find_if(snapshot.items.begin(),snapshot.items.end(),
        [&](const Item& item){return ILIsEqual(item.id.get(),id)!=FALSE;});
    return match==snapshot.items.end()?nullptr:&*match;
}
bool SameIdentities(const Snapshot& a,const Snapshot& b) {
    return a.items.size()==b.items.size() &&
        std::all_of(a.items.begin(),a.items.end(),[&](const Item& item){return Find(b,item.id.get())!=nullptr;});
}
bool Verify(const Desktop& desktop,const Snapshot& original,const std::vector<Point>& targets) {
    Snapshot current;
    if (!Capture(desktop,current,true) || !SameGeometry(original,current) ||
        !SameIdentities(original,current) || targets.size()!=original.items.size()) return false;
    for (std::size_t i=0;i<targets.size();++i)
        if (!Same(Find(current,original.items[i].id.get())->position,targets[i])) return false;
    return true;
}
std::vector<Point> Positions(const Snapshot& snapshot) {
    std::vector<Point> result;
    for (const auto& item:snapshot.items) result.push_back(item.position);
    return result;
}
bool Position(const Desktop& desktop,const Snapshot& source,const Snapshot& current,
              const std::vector<Point>& positions) {
    if (source.items.empty() || positions.size()!=source.items.size()) return false;
    std::vector<PCUITEMID_CHILD> ids;
    std::vector<POINT> points;
    for (std::size_t i=0;i<positions.size();++i) {
        const auto* actual=Find(current,source.items[i].id.get());
        if (!actual) return false;
        ids.push_back(actual->id.get());
        points.push_back({positions[i].x,positions[i].y});
    }
    return SUCCEEDED(desktop.folder->SelectAndPositionItems(static_cast<UINT>(ids.size()),ids.data(),points.data(),SVSI_POSITIONITEM));
}
bool SetCustomPosition(const Desktop& desktop,bool enabled) {
    return SUCCEEDED(desktop.options->SetFolderViewOptions(FVO_CUSTOMPOSITION,enabled?FVO_CUSTOMPOSITION:FVO_DEFAULT));
}
bool OriginalPositionsInWork(const Snapshot& snapshot) {
    return std::all_of(snapshot.items.begin(),snapshot.items.end(),[&](const Item& item){
        return item.position.x>=snapshot.work.left && item.position.x<snapshot.work.right &&
               item.position.y>=snapshot.work.top && item.position.y<snapshot.work.bottom;
    });
}
// A tiny bounded binary journal, created exclusively and flushed before
// mutation. It is local evidence for explicit recovery after process failure.
// Never load a journal obtained from a third party.
template<class T> bool Write(HANDLE file,const T& value) {
    DWORD written=0;
    return WriteFile(file,&value,sizeof(value),&written,nullptr) && written==sizeof(value);
}
template<class T> bool Read(HANDLE file,T& value) {
    DWORD bytes=0;
    return ReadFile(file,&value,sizeof(value),&bytes,nullptr) && bytes==sizeof(value);
}
bool Save(const wchar_t* path,const Snapshot& value) {
    const HANDLE file=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    const DWORD count=static_cast<DWORD>(value.items.size());
    bool ok=Write(file,Magic)&&Write(file,value.flags)&&Write(file,value.options)&&
        Write(file,value.monitor)&&Write(file,value.work)&&Write(file,value.client)&&Write(file,value.spacing)&&
        Write(file,value.dpi)&&Write(file,value.viewMode)&&Write(file,value.iconSize)&&Write(file,count);
    for (const auto& item:value.items) {
        const UINT bytes=ILGetSize(item.id.get());
        DWORD written=0;
        ok=ok&&Write(file,item.position)&&Write(file,bytes)&&
            WriteFile(file,item.id.get(),bytes,&written,nullptr)&&written==bytes;
    }
    ok=ok&&FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok) DeleteFileW(path);
    return ok;
}
bool ValidSerializedPidl(const unsigned char* bytes, UINT size) {
    UINT at=0;
    while (size-at>=2) {
        USHORT cb=0; std::memcpy(&cb,bytes+at,sizeof(cb));
        if (cb==0) return size-at==2 && at>0;
        if (cb<2 || cb>size-at-2) return false;
        at+=cb;
    }
    return false;
}
bool Load(const wchar_t* path,Snapshot& result) {
    const HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    DWORD magic=0,count=0;
    Snapshot value;
    bool ok=Read(file,magic)&&magic==Magic&&Read(file,value.flags)&&Read(file,value.options)&&
        Read(file,value.monitor)&&Read(file,value.work)&&Read(file,value.client)&&Read(file,value.spacing)&&
        Read(file,value.dpi)&&Read(file,value.viewMode)&&Read(file,value.iconSize)&&Read(file,count)&&count<=MaxItems;
    for (DWORD i=0;ok&&i<count;++i) {
        Point position{}; UINT bytes=0;
        if (!Read(file,position)||!Read(file,bytes)||bytes<4||bytes>MaxPidlBytes) { ok=false; break; }
        Pidl id(static_cast<ITEMID_CHILD*>(CoTaskMemAlloc(bytes)));
        DWORD read=0;
        if (!id||!ReadFile(file,id.get(),bytes,&read,nullptr)||read!=bytes||
            !ValidSerializedPidl(reinterpret_cast<const unsigned char*>(id.get()),bytes)||
            std::any_of(value.items.begin(),value.items.end(),[&](const Item& item){return ILIsEqual(item.id.get(),id.get());})) {
            ok=false; break;
        }
        value.items.push_back({std::move(id),position});
    }
    char extra=0; DWORD read=0;
    ok=ok&&ReadFile(file,&extra,1,&read,nullptr)&&read==0&&OriginalPositionsInWork(value);
    CloseHandle(file);
    if (ok) result=std::move(value);
    return ok;
}
bool Recover(const Snapshot& original) {
    Desktop desktop; Snapshot current;
    if (!OpenDesktop(desktop)||!Capture(desktop,current,true)||!SameGeometry(original,current)||
        !SameIdentities(original,current)||original.flags!=current.flags ||
        (original.options&~FVO_CUSTOMPOSITION)!=(current.options&~FVO_CUSTOMPOSITION)) return false;
    const auto positions=Positions(original);
    bool positionsRestored=Verify(desktop,original,positions);
    if (!positionsRestored) {
        const bool ready=(current.options&FVO_CUSTOMPOSITION)!=0 || SetCustomPosition(desktop,true);
        const bool requested=ready&&Position(desktop,original,current,positions);
        positionsRestored=requested&&Verify(desktop,original,positions);
    }
    // Restore the one flag touched even if the position request was rejected.
    FOLDERVIEWOPTIONS effective=FVO_DEFAULT;
    const bool flagRestored=SUCCEEDED(desktop.options->GetFolderViewOptions(&effective)) &&
        ((effective&FVO_CUSTOMPOSITION)==(original.options&FVO_CUSTOMPOSITION) ||
         SetCustomPosition(desktop,(original.options&FVO_CUSTOMPOSITION)!=0));
    Snapshot finalState;
    return positionsRestored&&flagRestored&&Verify(desktop,original,positions)&&Capture(desktop,finalState,true)&&
        original.flags==finalState.flags&&original.options==finalState.options;
}
bool SamePoint(Point a, Point b) { return Same(a,b); }
bool RoundTrip(const Desktop& desktop,const Snapshot& original,const wchar_t* journal) {
    if (original.items.empty()||!OriginalPositionsInWork(original)) return false;
    const auto targets=RightLayout(original.work,original.spacing,Positions(original),(original.flags&FWF_SNAPTOGRID)!=0);
    const auto before=Positions(original);
    if (!targets || std::equal(targets->begin(),targets->end(),before.begin(),SamePoint) || !Save(journal,original)) return false;
    std::puts("Recovery journal flushed; testing right alignment.");
    Snapshot current;
    const bool ready=Capture(desktop,current,true)&&SameGeometry(original,current)&&
        SameIdentities(original,current)&&original.flags==current.flags&&original.options==current.options&&
        Verify(desktop,original,Positions(original));
    bool aligned=false;
    if (ready) aligned=((original.options&FVO_CUSTOMPOSITION)!=0 || SetCustomPosition(desktop,true)) &&
        Position(desktop,original,current,*targets)&&Verify(desktop,original,*targets);
    if (!ready) {
        // No mutation was attempted. Do not let a stale recovery file undo
        // a user's own change made after the initial enumeration.
        DeleteFileW(journal);
        std::puts("Desktop changed before placement; experiment cancelled.");
        return false;
    }
    const bool recovered=Recover(original);
    std::printf("Placement readback=%s; original positions and flags restored=%s\n",aligned?"PASS":"FAIL",recovered?"PASS":"FAIL");
    if (!recovered) {
        std::puts("Recovery journal retained. Reconnect the original display and run --restore.");
        return false;
    }
    if (!DeleteFileW(journal)) { std::puts("Restored, but could not delete recovery journal."); return false; }
    return aligned;
}
void Inspect(const Desktop& desktop,const Snapshot& snapshot) {
    std::printf("ShellView=%p dpi=%u client=%ld,%ld - %ld,%ld\n",static_cast<void*>(desktop.hwnd),snapshot.dpi,
        snapshot.client.left,snapshot.client.top,snapshot.client.right,snapshot.client.bottom);
    std::printf("Flags=%08lx Options=%08lx mode=%lu iconSize=%d spacing=%ld,%ld items=%zu\n",snapshot.flags,
        static_cast<DWORD>(snapshot.options),snapshot.viewMode,snapshot.iconSize,snapshot.spacing.x,snapshot.spacing.y,snapshot.items.size());
    std::printf("Work(view client)=%ld,%ld - %ld,%ld\n",snapshot.work.left,snapshot.work.top,snapshot.work.right,snapshot.work.bottom);
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR mon,HDC,LPRECT,LPARAM)->BOOL{
        MONITORINFO info{sizeof(info)};
        if(GetMonitorInfoW(mon,&info))std::printf("Monitor=%ld,%ld,%ld,%ld work=%ld,%ld,%ld,%ld primary=%d\n",
            info.rcMonitor.left,info.rcMonitor.top,info.rcMonitor.right,info.rcMonitor.bottom,
            info.rcWork.left,info.rcWork.top,info.rcWork.right,info.rcWork.bottom,(info.dwFlags&MONITORINFOF_PRIMARY)!=0);
        return TRUE;
    },0);
}
}
int wmain(int argc,wchar_t** argv) {
    const bool inspect=argc==1, roundTrip=argc==3&&wcscmp(argv[1],L"--round-trip")==0,
        restore=argc==3&&wcscmp(argv[1],L"--restore")==0;
    if (!inspect&&!roundTrip&&!restore) {
        std::puts("Usage: probe.exe [--round-trip JOURNAL | --restore JOURNAL]");
        return 2;
    }
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)||
        FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 1;
    struct Apartment { ~Apartment(){CoUninitialize();} } apartment;
    if (restore) {
        Snapshot original;
        if (!Load(argv[2],original)||!Recover(original)) {std::puts("Restore refused or unverified; journal retained."); return 1;}
        std::puts("Original positions and flags restored.");
        return DeleteFileW(argv[2])?0:1;
    }
    Desktop desktop; Snapshot original;
    if (!OpenDesktop(desktop)||!Capture(desktop,original,!inspect)) {
        std::puts("Desktop unavailable, or write-mode prerequisites not met.");
        return 1;
    }
    Inspect(desktop,original);
    if (inspect) return 0;
    return RoundTrip(desktop,original,argv[2])?0:1;
}
