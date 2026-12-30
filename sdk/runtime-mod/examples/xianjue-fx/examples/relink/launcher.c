/*
Copyright (c) 2026 xixiyii
Xianjue FX is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan
PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY
KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details.
*/
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>

/* Only the launched game inherits the local explicit Vulkan layer. */
int WINAPI wWinMain(HINSTANCE self,HINSTANCE prev,PWSTR args,int show){
    (void)self;(void)prev;(void)args;(void)show;
    wchar_t root[32768],folder[32768],game[32768];
    DWORD n=GetModuleFileNameW(NULL,root,32768);
    if(!n||n>=32600)return 1;
    wchar_t *slash=wcsrchr(root,L'\\');
    if(!slash)return 1;
    *slash=0;
    swprintf(game,32768,L"%ls\\mhguxx-relink.exe",root);
    swprintf(folder,32768,L"%ls\\runtime_mods\\xianjue-fx-glavenus\\depth",root);
    if(GetFileAttributesW(game)==INVALID_FILE_ATTRIBUTES||GetFileAttributesW(folder)==INVALID_FILE_ATTRIBUTES){
        MessageBoxW(NULL,L"Place XianjueFX.exe and runtime_mods beside mhguxx-relink.exe.",L"Xianjue FX",MB_OK|MB_ICONERROR);
        return 2;
    }
    if(!SetEnvironmentVariableW(L"VK_LAYER_PATH",folder)||
       !SetEnvironmentVariableW(L"VK_INSTANCE_LAYERS",L"VK_LAYER_Xianjue_Relink"))return 3;
    STARTUPINFOW si={.cb=sizeof si};
    PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(game,NULL,NULL,NULL,FALSE,0,NULL,root,&si,&pi)){
        MessageBoxW(NULL,L"Unable to launch mhguxx-relink.exe.",L"Xianjue FX",MB_OK|MB_ICONERROR);
        return 4;
    }
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess,INFINITE);
    DWORD code=5;
    GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);
    return (int)code;
}
