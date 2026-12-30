/* Steam Deck test: starts the port and keeps what it prints, and how it ended, in essai_portage.log */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    char dir[MAX_PATH], exe[MAX_PATH], log[MAX_PATH], line[600]; char* slash; DWORD n, code = 0, t0; STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE };
    const char* (__cdecl *ver)(void) = (const char* (__cdecl *)(void))GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version");
    GetModuleFileNameA(0, dir, MAX_PATH); slash = strrchr(dir, '\\'); if (slash) slash[1] = 0;
    snprintf(exe, MAX_PATH, "%srunaway_native.exe", dir); snprintf(log, MAX_PATH, "%sessai_portage.log", dir);
    HANDLE h = CreateFileA(log, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return 1;
    char data[MAX_PATH + 16]; snprintf(data, sizeof data, "%sRunaway.exe", dir);
    snprintf(line, sizeof line, "dossier : %s\r\nwine : %s\r\nRunaway.exe : %s\r\n", dir, ver ? ver() : "non (Windows)",
             GetFileAttributesA(data) != INVALID_FILE_ATTRIBUTES ? "present" : "ABSENT");
    WriteFile(h, line, (DWORD)strlen(line), &n, 0);
    si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = h; si.hStdError = h;
    if (strstr(cmd, "--cache")) { si.dwFlags |= STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWMINNOACTIVE; }
    if (!GetEnvironmentVariableA("RUNAWAY_TOUCH", line, sizeof line)) SetEnvironmentVariableA("RUNAWAY_TOUCH", "1");      /* the Deck is a touch screen */
    t0 = GetTickCount();
    if (!CreateProcessA(exe, 0, 0, 0, TRUE, 0, 0, dir, &si, &pi)) {
        snprintf(line, sizeof line, "impossible de lancer %s (erreur %lu)\r\n", exe, GetLastError()); WriteFile(h, line, (DWORD)strlen(line), &n, 0); CloseHandle(h);
        MessageBoxA(0, line, "Essai du portage", MB_OK); return 2;
    }
    snprintf(line, sizeof line, "portage lance, pid %lu\r\n", pi.dwProcessId); WriteFile(h, line, (DWORD)strlen(line), &n, 0);
    WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code);
    SetFilePointer(h, 0, 0, FILE_END);
    snprintf(line, sizeof line, "\r\nfin apres %lu s, code %08lx\r\n", (GetTickCount() - t0) / 1000, code); WriteFile(h, line, (DWORD)strlen(line), &n, 0);
    CloseHandle(h);
    return 0;
}
