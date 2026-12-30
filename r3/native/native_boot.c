/* The native exe: a tiny program without C runtime, linked at 0x400000 so that the original image's address range belongs to us (.orig below);
   it maps the original exe's data sections at their addresses, then loads native_game.dll (the game's own code, recompiled) and runs it.
   Code addresses of the original (0x401000..) get trampolines to our functions (see native_main.c), except the first pages, which hold this stub. */
#include <windows.h>
#ifndef EXE_NAME
#define EXE_NAME "Runaway.exe"
#endif
#ifndef ORIG_SIZE
#define ORIG_SIZE 0x700000      /* the original image's address range (Runaway 2: 0x1280000) */
#endif
#pragma bss_seg(".orig")
char orig_area[ORIG_SIZE];
#pragma bss_seg()
static void say(const char* s) { DWORD n; int l = 0; while (s[l]) l++; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, l, &n, 0); }
static int map_original(const char* exe) {
    HANDLE f = CreateFileA(exe, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); DWORD n, sz; unsigned char* b; int i, copied = 0;
    IMAGE_DOS_HEADER* d; IMAGE_NT_HEADERS32* nt; IMAGE_SECTION_HEADER* s; DWORD old;
    if (f == INVALID_HANDLE_VALUE) return 1;
    sz = GetFileSize(f, 0); b = (unsigned char*)VirtualAlloc(0, sz, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); ReadFile(f, b, sz, &n, 0); CloseHandle(f);
    d = (IMAGE_DOS_HEADER*)b; nt = (IMAGE_NT_HEADERS32*)(b + d->e_lfanew); s = IMAGE_FIRST_SECTION(nt);
    VirtualProtect((void*)0x401000, 0xB00000 - 0x401000 + (ORIG_SIZE > 0x700000 ? ORIG_SIZE - 0x700000 : 0), PAGE_EXECUTE_READWRITE, &old);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        unsigned char* dst = (unsigned char*)nt->OptionalHeader.ImageBase + s[i].VirtualAddress; DWORD k;
        if (!lstrcmpA((char*)s[i].Name, ".text")) { /* the original code is mapped from 0x401600 on: this stub's own code ends below that, and original code calls functions in the rest of its page */ DWORD o = 0x600; if (s[i].SizeOfRawData > o) for (k = o; k < s[i].SizeOfRawData; k++) dst[k] = b[s[i].PointerToRawData + k]; continue; }
        for (k = 0; k < s[i].SizeOfRawData; k++) dst[k] = b[s[i].PointerToRawData + k];
        copied++;
    }
    /* the original code calls its imports through the IAT (call [0x5a61xx]): resolve them like the Windows loader would (the file holds unresolved thunks) */
    {
        IMAGE_DATA_DIRECTORY* dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; unsigned char* ib = (unsigned char*)nt->OptionalHeader.ImageBase;
        if (dd->VirtualAddress) {
            IMAGE_IMPORT_DESCRIPTOR* d2 = (IMAGE_IMPORT_DESCRIPTOR*)(ib + dd->VirtualAddress);
            for (; d2->Name; d2++) {
                HMODULE m = LoadLibraryA((char*)(ib + d2->Name)); DWORD* oft = (DWORD*)(ib + (d2->OriginalFirstThunk ? d2->OriginalFirstThunk : d2->FirstThunk)); DWORD* ft = (DWORD*)(ib + d2->FirstThunk);
                if (!m) continue;
                for (; *oft; oft++, ft++) {
                    FARPROC fp = (*oft & 0x80000000) ? GetProcAddress(m, (LPCSTR)(*oft & 0xffff)) : GetProcAddress(m, (LPCSTR)(ib + *oft + 2));
                    if (fp) *ft = (DWORD)fp;
                }
            }
        }
    }
    return 0;
}
static void hex(unsigned v) { char t[11]; int i; for (i = 0; i < 8; i++) t[i] = "0123456789abcdef"[(v >> (28 - 4 * i)) & 15]; t[8] = 13; t[9] = 10; t[10] = 0; say(t); }
static LONG WINAPI filt(EXCEPTION_POINTERS* e) { say("boot crash eip "); hex((unsigned)e->ExceptionRecord->ExceptionAddress); say("info "); hex((unsigned)e->ExceptionRecord->ExceptionInformation[1]); ExitProcess(9); return 0; }
void boot(void) {
    SetUnhandledExceptionFilter(filt);
    char path[MAX_PATH]; int (*game_main)(void*, int); HMODULE m; int i, r;
    /* the game folder: the loader's own one when the original exe is in it (a copy on another machine), else the development install */
    GetModuleFileNameA(0, path, MAX_PATH); for (i = lstrlenA(path); i > 0 && path[i - 1] != 92; i--); path[i] = 0; lstrcatA(path, EXE_NAME);
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) path[i] = 0;
    else {      /* not beside the loader: RUNAWAY_GAME (a folder), else the development install */
        char env[MAX_PATH]; int n = GetEnvironmentVariableA("RUNAWAY_GAME", env, MAX_PATH - 20);
        if (n > 0 && n < MAX_PATH - 20) { lstrcpyA(path, env); n = lstrlenA(path); if (path[n - 1] != 92 && path[n - 1] != '/') lstrcatA(path, "/"); lstrcatA(path, EXE_NAME); }
        else lstrcpyA(path, "C:/Games/Runaway - A Road Adventure/" EXE_NAME);
        if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) { say(EXE_NAME " not found: put the loader in the game folder, or set RUNAWAY_GAME\r\n"); ExitProcess(4); }
        path[lstrlenA(path) - lstrlenA(EXE_NAME)] = 0;      /* strip the exe name */
    }
    SetDllDirectoryA(path); SetCurrentDirectoryA(path);      /* the game folder's ddraw.dll etc. come before the system's */
    if (map_original(EXE_NAME)) { say("cannot read the original exe\r\n"); ExitProcess(1); }
    say("B1\r\n"); GetModuleFileNameA(0, path, MAX_PATH); for (i = lstrlenA(path); i > 0 && path[i - 1] != 92; i--); path[i] = 0; lstrcatA(path, "native_game.dll");
    m = LoadLibraryA(path); say("B2\r\n"); if (!m) { say("cannot load native_game.dll\r\n"); ExitProcess(2); }
    game_main = (int (*)(void*, int))GetProcAddress(m, "game_main"); if (!game_main) { say("no game_main\r\n"); ExitProcess(3); }
    say("B3\r\n"); r = game_main(GetModuleHandleA(0), SW_SHOW); ExitProcess(r);
}
