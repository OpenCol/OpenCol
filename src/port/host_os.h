/* host_os.h -- what a log and a crash report ask the host's system (host_os.cpp). Its own file:
 * windows.h defines near and far, which the port's types use, so port.h is not included there. */
#ifndef PORT_HOST_OS_H
#define PORT_HOST_OS_H

/* the system and its version: "Darwin 25.5.0", "Windows 10.0.19045" */
const char *host_os_name(void);
/* this process's id, and whether a process with that id still runs */
long host_pid(void);
int host_pid_alive(long pid);
/* the native stack of the caller, a frame a line: "  #3 opencol+0x1a2b3c name", the frame's module and its
 * offset in it (with the release's symbols kept in CI, the offset names the function). skip: frames left
 * out after host_backtrace's own */
void host_backtrace(char *out, unsigned size, int skip);
#endif
