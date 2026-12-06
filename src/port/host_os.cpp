/* host_os.cpp -- what a log and a crash report ask the host's system (host_os.h). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <signal.h>
#include <sys/utsname.h>
#include <unistd.h>
#endif
#include "host_os.h"

const char *host_os_name(void)
{
    static std::string s;
    if (!s.empty())
        return s.c_str();
#ifdef _WIN32
    s = "Windows";
    typedef LONG(WINAPI * RtlGetVersionFn)(
        OSVERSIONINFOW *); /* GetVersionEx says 6.2 to a program without a manifest */
    if (HMODULE nt = GetModuleHandleA("ntdll.dll"))
        if (RtlGetVersionFn f = (RtlGetVersionFn)(void *)GetProcAddress(nt, "RtlGetVersion")) {
            OSVERSIONINFOW v;
            memset(&v, 0, sizeof v);
            v.dwOSVersionInfoSize = sizeof v;
            if (f(&v) == 0)
                s += " " + std::to_string(v.dwMajorVersion) + "." + std::to_string(v.dwMinorVersion) + "."
                    + std::to_string(v.dwBuildNumber);
        }
#else
    struct utsname u;
    s = uname(&u) == 0 ? std::string(u.sysname) + " " + u.release : "?";
#endif
    return s.c_str();
}

long host_pid(void)
{
#ifdef _WIN32
    return (long)GetCurrentProcessId();
#else
    return (long)getpid();
#endif
}

int host_pid_alive(long pid)
{
    if (pid <= 0)
        return 0;
#ifdef _WIN32
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
    if (!h)
        return 0;
    int alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return alive;
#else
    return kill((pid_t)pid, 0) == 0;
#endif
}

static const char *base_name(const char *path)
{
    const char *b = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            b = p + 1;
    return b;
}

void host_backtrace(char *out, unsigned size, int skip)
{
    std::string s;
    void *frames[64];
#ifdef _WIN32
    int n = (int)RtlCaptureStackBackTrace((DWORD)(skip + 1), 64, frames, nullptr);
    for (int i = 0; i < n; i++) {
        char line[512], file[MAX_PATH] = "?";
        HMODULE m = nullptr;
        uintptr_t off = (uintptr_t)frames[i];
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                                   | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)frames[i], &m)
            && m) {
            GetModuleFileNameA(m, file, sizeof file);
            off -= (uintptr_t)m;
        }
        snprintf(line, sizeof line, "  #%d %s+0x%llx\n", i, base_name(file), (unsigned long long)off);
        s += line;
    }
#else
    int n = backtrace(frames, 64);
    for (int i = skip + 1; i < n; i++) {
        char line[512];
        Dl_info info;
        if (dladdr(frames[i], &info) && info.dli_fname) {
            uintptr_t off = (uintptr_t)frames[i] - (uintptr_t)info.dli_fbase;
            snprintf(line, sizeof line, "  #%d %s+0x%llx %s\n", i - skip - 1, base_name(info.dli_fname),
                     (unsigned long long)off, info.dli_sname ? info.dli_sname : "");
        } else
            snprintf(line, sizeof line, "  #%d %p\n", i - skip - 1, frames[i]);
        s += line;
    }
#endif
    if (!size)
        return;
    size_t k = s.size() < size - 1 ? s.size() : size - 1;
    memcpy(out, s.data(), k);
    out[k] = 0;
}
