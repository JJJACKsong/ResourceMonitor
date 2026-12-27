/* One fixed Zen 3 package-temperature sensor. No commands or paths from IPC. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <intrin.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
typedef HRESULT (WINAPI *OpenFn)(HANDLE *);
typedef HRESULT (WINAPI *LoadFn)(HANDLE,const UCHAR *,SIZE_T);
typedef HRESULT (WINAPI *ReadFn)(HANDLE,PCSTR,const ULONG64 *,SIZE_T,ULONG64 *,SIZE_T,SIZE_T *);
typedef HRESULT (WINAPI *CloseFn)(HANDLE);
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,PWSTR args,int show)
{
    (void)prev; (void)show;
    int r[4];
    __cpuid(r,0);
    if (r[1]!=0x68747541 || r[3]!=0x69746e65 || r[2]!=0x444D4163) return 1;
    __cpuid(r,1);
    if (((r[0]>>8)&15)!=15 || ((r[0]>>20)&255)!=10) return 1;
    BOOL logon = wcscmp(args,L"--logon")==0;
    HANDLE parent=NULL;
    volatile LONG *value=NULL;
    for (int attempt=0; attempt<(logon ? 120 : 1); ++attempt) {
        if (attempt) Sleep(1000);
        DWORD pid=0;
        if (logon) {
            HWND host=FindWindowW(L"ResourceMonitorWnd",NULL);
            if (!host || !GetWindowThreadProcessId(host,&pid)) continue;
        } else pid=wcstoul(args,NULL,10);
        parent=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if (!parent) continue;
        WCHAR image[MAX_PATH];
        DWORD length=MAX_PATH;
        if (QueryFullProcessImageNameW(parent,0,image,&length)) {
            WCHAR *base=wcsrchr(image,L'\\');
            if (base && !_wcsicmp(base+1,L"ResourceMonitor.exe")) {
                WCHAR name[80];
                swprintf(name,80,L"Local\\ResourceMonitor.Temp.%lu",pid);
                HANDLE mapping=OpenFileMappingW(FILE_MAP_WRITE,FALSE,name);
                if (mapping) {
                    value=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,8);
                    CloseHandle(mapping);
                }
            }
        }
        if (value) break;
        CloseHandle(parent);
        parent=NULL;
    }
    if (!value) return 3;
    WCHAR root[MAX_PATH], lib[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_PROGRAM_FILES,NULL,SHGFP_TYPE_CURRENT,root))) return 4;
    int len=swprintf(lib,MAX_PATH,L"%ls\\PawnIO\\PawnIOLib.dll",root);
    if (len<=0 || len>=MAX_PATH) return 4;
    HMODULE m=LoadLibraryExW(lib,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!m) return 4;
    OpenFn open=(OpenFn)GetProcAddress(m,"pawnio_open");
    LoadFn load=(LoadFn)GetProcAddress(m,"pawnio_load");
    ReadFn readTemp=(ReadFn)GetProcAddress(m,"pawnio_execute");
    CloseFn close=(CloseFn)GetProcAddress(m,"pawnio_close");
    if (!open || !load || !readTemp || !close) return 5;
    HRSRC res=FindResourceW(inst,MAKEINTRESOURCEW(1),RT_RCDATA);
    const BYTE *blob=LockResource(LoadResource(inst,res));
    HANDLE h=NULL;
    if (!blob || FAILED(open(&h))) return 6;
    if (FAILED(load(h,blob,SizeofResource(inst,res)))) { close(h); return 7; }
    int failures=0;
    do {
        ULONG64 sensor=0x59800, raw=0;
        SIZE_T count=0;
        LONG t=0;
        if (SUCCEEDED(readTemp(h,"ioctl_read_smn",&sensor,1,&raw,1,&count)) && count && raw && raw<UINT32_MAX) {
            t=(LONG)(((raw>>21)*5+2)/4);
            if ((raw & (1<<19)) || (raw & 0x30000)==0x30000) t-=490;
            if (t<1 || t>1300) t=0;
        }
        InterlockedExchange(value,t);
        InterlockedExchange(value+1,(LONG)GetTickCount());
        failures=t ? 0 : failures+1;
    } while (failures<8 && WaitForSingleObject(parent,1500)==WAIT_TIMEOUT);
    close(h);
    return failures ? 8 : 0;
}
