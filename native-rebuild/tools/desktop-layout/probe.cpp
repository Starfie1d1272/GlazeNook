#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <exdisp.h>
#include <servprov.h>
#include <shlguid.h>
#include <wrl/client.h>
#include <cstdio>
using Microsoft::WRL::ComPtr;
int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT r = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(r)) return 1;
    struct Apartment { ~Apartment(){CoUninitialize();} } apartment;
    ComPtr<IShellWindows> windows;
    r=CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&windows));
    if(FAILED(r)){printf("ShellWindows=%08lx\n",r);return 1;}
    VARIANT loc{}, empty{}; loc.vt=VT_I4; loc.lVal=CSIDL_DESKTOP;
    long shellHwnd=0; ComPtr<IDispatch> dispatch;
    r=windows->FindWindowSW(&loc,&empty,SWC_DESKTOP,&shellHwnd,SWFO_NEEDDISPATCH,&dispatch);
    if(FAILED(r)||!dispatch){printf("FindWindowSW=%08lx\n",r);return 1;}
    ComPtr<IServiceProvider> service;
    r=dispatch.As(&service);
    if(FAILED(r)) return 1;
    ComPtr<IShellBrowser> browser;
    r=service->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser));
    if(FAILED(r)){printf("QueryService=%08lx\n",r);return 1;}
    ComPtr<IShellView> view; r=browser->QueryActiveShellView(&view);
    if(FAILED(r))return 1;
    ComPtr<IFolderView2> folder; r=view.As(&folder);
    if(FAILED(r)){printf("IFolderView2=%08lx\n",r);return 1;}
    DWORD flags=0;HRESULT f=folder->GetCurrentFolderFlags(&flags);
    ComPtr<IFolderViewOptions> options;
    HRESULT o=view.As(&options); FOLDERVIEWOPTIONS viewOpts=FVO_DEFAULT;
    if(SUCCEEDED(o))o=options->GetFolderViewOptions(&viewOpts);
    POINT spacing{}; HRESULT sp=folder->GetSpacing(&spacing);
    HWND viewHwnd{}; view->GetWindow(&viewHwnd);
    RECT rect{}; GetClientRect(viewHwnd,&rect); POINT origin{}; ClientToScreen(viewHwnd,&origin);
    printf("ShellView hwnd=%p dpi=%u origin=%ld,%ld client=%ld,%ld\n",(void*)viewHwnd,GetDpiForWindow(viewHwnd),origin.x,origin.y,rect.right,rect.bottom);
    printf("Flags=%08lx hr=%08lx autoArrange=%s snapToGrid=%s GetAutoArrange=%08lx\n",flags,f,(flags&FWF_AUTOARRANGE)?"YES":"NO",(flags&FWF_SNAPTOGRID)?"YES":"NO",folder->GetAutoArrange());
    printf("Options=%08lx hr=%08lx customPosition=%s spacing=%ld,%ld hr=%08lx\n",(DWORD)viewOpts,o,(viewOpts&FVO_CUSTOMPOSITION)?"YES":"NO",spacing.x,spacing.y,sp);
    ComPtr<IEnumIDList> items; HRESULT ir=folder->Items(SVGIO_ALLVIEW,IID_PPV_ARGS(&items));
    UINT seen=0,positioned=0; LONG minX=LONG_MAX,minY=LONG_MAX,maxX=LONG_MIN,maxY=LONG_MIN;
    if(SUCCEEDED(ir)&&items) {
        PITEMID_CHILD pidl=nullptr;
        while(items->Next(1,&pidl,nullptr)==S_OK) {
            ++seen; POINT p{};
            if(SUCCEEDED(folder->GetItemPosition(pidl,&p))) {
                ++positioned; if(p.x<minX)minX=p.x;if(p.x>maxX)maxX=p.x;
                if(p.y<minY)minY=p.y;if(p.y>maxY)maxY=p.y;
            }
            CoTaskMemFree(pidl); pidl=nullptr;
        }
    }
    printf("Enumerate=%08lx items=%u positioned=%u bounds=%ld,%ld - %ld,%ld\n",ir,seen,positioned,minX,minY,maxX,maxY);
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR mon,HDC,LPRECT,LPARAM)->BOOL{
        MONITORINFO info{}; info.cbSize=sizeof(info);
        if(GetMonitorInfoW(mon,&info))printf("Monitor=%ld,%ld,%ld,%ld work=%ld,%ld,%ld,%ld primary=%d\n",info.rcMonitor.left,info.rcMonitor.top,info.rcMonitor.right,info.rcMonitor.bottom,info.rcWork.left,info.rcWork.top,info.rcWork.right,info.rcWork.bottom,(info.dwFlags&MONITORINFOF_PRIMARY)!=0);
        return TRUE;
    },0);
    return 0;
}
