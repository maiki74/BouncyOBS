// SPDX-License-Identifier: GPL-2.0-or-later
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include "binary.h"

static const wchar_t *title=L"BouncyOBS 1.0.0 • OBS Studio 33 x64";
static int fail(void) {
    wchar_t message[512];
    swprintf(message,512,L"Falha ao instalar (erro %lu). Feche o OBS e execute o instalador como administrador.",GetLastError());
    MessageBoxW(NULL,message,title,MB_ICONERROR);
    return 1;
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,PWSTR args,int show)
{
    wchar_t root[MAX_PATH],dir[MAX_PATH],dest[MAX_PATH],tmp[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_COMMON_APPDATA,NULL,0,root))) return fail();
    if (wcslen(root)>MAX_PATH-100) return fail();
    swprintf(dir,MAX_PATH,L"%ls\\obs-studio\\plugins\\bouncy-obs\\bin\\64bit",root);
    swprintf(dest,MAX_PATH,L"%ls\\bouncy-obs.dll",dir);
    if (MessageBoxW(NULL,L"Instalar ou atualizar o BouncyOBS para todos os usuários?\n\nFeche o OBS antes de continuar. Suas cenas não serão alteradas.",title,MB_YESNO|MB_ICONQUESTION)!=IDYES) return 0;
    int result=SHCreateDirectoryExW(NULL,dir,NULL);
    if (result && result!=ERROR_ALREADY_EXISTS && result!=ERROR_FILE_EXISTS) { SetLastError(result); return fail(); }
    swprintf(tmp,MAX_PATH,L"%ls\\setup-%lu.tmp",dir,GetCurrentProcessId());
    HANDLE file=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return fail();
    DWORD count=0;
    BOOL ok=WriteFile(file,plugin,sizeof(plugin),&count,NULL) && count==sizeof(plugin) && FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok || !MoveFileExW(tmp,dest,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        DWORD err=GetLastError(); DeleteFileW(tmp); SetLastError(err); return fail();
    }
    MessageBoxW(NULL,L"Instalação concluída. Abra o OBS e escolha Fontes → + → BouncyOBS • Avatar reativo.",title,MB_OK|MB_ICONINFORMATION);
    return 0;
}
