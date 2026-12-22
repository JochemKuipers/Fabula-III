// POSIX implementations of the Win32 calls the runtime already makes.
#ifndef _WIN32
#include <windows.h>
#include <xinput.h>
#include <shlobj.h>

#include <SDL3/SDL.h>

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <linux/futex.h>
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <ucontext.h>
#include <cstdio>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

thread_local DWORD g_last_error = 0;

std::string Narrow(LPCWSTR w) {
  std::string s;
  if (!w) return s;
  for (; *w; ++w) {
    wchar_t c = *w == L'\\' ? L'/' : *w;
    if (c < 0x80) s.push_back((char)c);
    else if (c < 0x800) { s.push_back((char)(0xC0 | (c >> 6))); s.push_back((char)(0x80 | (c & 0x3F))); }
    else { s.push_back((char)(0xE0 | (c >> 12))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
  }
  return s;
}
void Widen(const char* s, wchar_t* out, size_t n) {
  size_t i = 0;
  for (; s && s[i] && i + 1 < n; ++i) out[i] = (unsigned char)s[i];
  if (n) out[i < n ? i : n - 1] = 0;
}
void FileTimeFromTimespec(const timespec& ts, FILETIME& ft) {
  uint64_t v = (uint64_t)ts.tv_sec * 10000000ull + (uint64_t)ts.tv_nsec / 100 + 116444736000000000ull;
  ft.dwLowDateTime = (DWORD)v; ft.dwHighDateTime = (DWORD)(v >> 32);
}
DWORD ErrnoToWin(int e) {
  switch (e) {
    case ENOENT: return ERROR_FILE_NOT_FOUND;
    case ENOTDIR: return ERROR_PATH_NOT_FOUND;
    case EEXIST: return ERROR_FILE_EXISTS;
    case EACCES: case EPERM: return ERROR_ACCESS_DENIED;
    case EFAULT: return ERROR_NOACCESS;
    default: return ERROR_INVALID_PARAMETER;
  }
}

enum class HKind { File, Find, Event, Sem, Thread, Map, View };
struct Handle {
  HKind kind;
  int fd = -1;
  // find
  DIR* dir = nullptr;
  std::string dirpath, pattern;
  // event / sem
  std::mutex mu;
  std::condition_variable cv;
  bool manual = false, signaled = false;
  LONG sem = 0, sem_max = 0;
  // thread
  pthread_t th{};
  DWORD exit_code = STILL_ACTIVE;
  bool joined = false;
  // map
  size_t map_size = 0;
  void* view = nullptr;
  size_t view_size = 0;
};
Handle* H(HANDLE h) { return h && h != INVALID_HANDLE_VALUE ? (Handle*)h : nullptr; }
HANDLE NewH(HKind k) { auto* h = new Handle{k}; return h; }

// ---- window / input ----
SDL_Window* g_win = nullptr;
WNDPROC g_proc = nullptr;
bool g_quit = false;
uint8_t g_keys[256]{};
int g_mx = 0, g_my = 0, g_mdx = 0, g_mdy = 0;
uint8_t g_mouse_btn = 0;
std::vector<MSG> g_msgs;
RAWINPUT g_raw{};
bool g_raw_pending = false;

int VkFromSdl(SDL_Scancode sc, SDL_Keycode key) {
  if (key >= SDLK_A && key <= SDLK_Z) return 'A' + (key - SDLK_A);
  if (key >= SDLK_0 && key <= SDLK_9) return '0' + (key - SDLK_0);
  switch (key) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return VK_RETURN;
    case SDLK_ESCAPE: return VK_ESCAPE;
    case SDLK_SPACE: return VK_SPACE;
    case SDLK_TAB: return VK_TAB;
    case SDLK_BACKSPACE: return VK_BACK;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return VK_SHIFT;
    case SDLK_LCTRL: case SDLK_RCTRL: return VK_CONTROL;
    case SDLK_LALT: case SDLK_RALT: return VK_MENU;
    case SDLK_LEFT: return VK_LEFT;
    case SDLK_RIGHT: return VK_RIGHT;
    case SDLK_UP: return VK_UP;
    case SDLK_DOWN: return VK_DOWN;
    case SDLK_F1: return VK_F1;
    case SDLK_F2: return VK_F2;
    case SDLK_F9: return VK_F9;
    case SDLK_INSERT: return VK_INSERT;
    case SDLK_DELETE: return VK_DELETE;
    case SDLK_HOME: return VK_HOME;
    case SDLK_END: return VK_END;
    case SDLK_PAGEUP: return VK_PRIOR;
    case SDLK_PAGEDOWN: return VK_NEXT;
    default: break;
  }
  (void)sc;
  return 0;
}
void PushMsg(UINT m, WPARAM w = 0, LPARAM l = 0) {
  MSG msg{}; msg.hwnd = (HWND)g_win; msg.message = m; msg.wParam = w; msg.lParam = l; g_msgs.push_back(msg);
}
void PumpSdl() {
  if (!g_win) return;
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) { PushMsg(WM_CLOSE); g_quit = true; }
    else if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
      int vk = VkFromSdl(e.key.scancode, e.key.key);
      if (vk) g_keys[vk] = e.type == SDL_EVENT_KEY_DOWN ? 0x80 : 0;
    } else if (e.type == SDL_EVENT_MOUSE_MOTION) {
      g_mx = (int)e.motion.x; g_my = (int)e.motion.y;
      g_mdx += (int)e.motion.xrel; g_mdy += (int)e.motion.yrel;
      g_raw = {}; g_raw.header.dwType = RIM_TYPEMOUSE; g_raw.data.mouse.lLastX = (LONG)e.motion.xrel; g_raw.data.mouse.lLastY = (LONG)e.motion.yrel;
      g_raw_pending = true; PushMsg(WM_INPUT, 0, 1);
    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
      int vk = e.button.button == SDL_BUTTON_LEFT ? VK_LBUTTON : e.button.button == SDL_BUTTON_RIGHT ? VK_RBUTTON : e.button.button == SDL_BUTTON_MIDDLE ? VK_MBUTTON : 0;
      if (vk) g_keys[vk] = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? 0x80 : 0;
      g_mx = (int)e.button.x; g_my = (int)e.button.y;
    }
  }
}

void* ThreadMain(void* p) {
  auto* a = (std::pair<LPTHREAD_START_ROUTINE, LPVOID>*)p;
  auto fn = a->first; auto arg = a->second; delete a;
  DWORD code = fn(arg);
  return (void*)(uintptr_t)code;
}

std::mutex g_view_mu;
std::unordered_map<uintptr_t, size_t> g_views;
std::mutex g_veh_mu;
std::vector<PVECTORED_EXCEPTION_HANDLER> g_veh;
LPTOP_LEVEL_EXCEPTION_FILTER g_unhandled = nullptr;
struct sigaction g_old_segv {};
void OnSegv(int sig, siginfo_t* info, void* uctx) {
  EXCEPTION_RECORD rec{};
  rec.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
  rec.ExceptionAddress = info->si_addr;
  rec.NumberParameters = 2;
  auto* uc = (ucontext_t*)uctx;
  // x86-64 page-fault error code bit 1: write.
  rec.ExceptionInformation[0] = (uc->uc_mcontext.gregs[REG_ERR] & 2) ? 1 : 0;
  rec.ExceptionInformation[1] = (ULONG_PTR)info->si_addr;
  CONTEXT ctx{}; ctx.Rip = (DWORD64)uc->uc_mcontext.gregs[REG_RIP];
  EXCEPTION_POINTERS ep{&rec, &ctx};
  std::vector<PVECTORED_EXCEPTION_HANDLER> hs;
  { std::lock_guard lk(g_veh_mu); hs = g_veh; }
  for (auto it = hs.rbegin(); it != hs.rend(); ++it) {
    if ((*it)(&ep) == EXCEPTION_CONTINUE_EXECUTION) return;
  }
  if (g_unhandled) g_unhandled(&ep);
  sigaction(sig, &g_old_segv, nullptr);
}
void EnsureSegv() {
  static bool once = [] {
    struct sigaction sa{}; sa.sa_sigaction = OnSegv; sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask); sigaction(SIGSEGV, &sa, &g_old_segv); return true;
  }();
  (void)once;
}

int Prot(DWORD p) {
  if (p == PAGE_NOACCESS) return PROT_NONE;
  if (p == PAGE_READONLY) return PROT_READ;
  return PROT_READ | PROT_WRITE;
}

}  // namespace

extern "C" {

DWORD WINAPI GetLastError(void) { return g_last_error; }
void WINAPI SetLastError(DWORD e) { g_last_error = e; }

BOOL WINAPI CloseHandle(HANDLE h) {
  Handle* x = H(h); if (!x) return FALSE;
  if (x->kind == HKind::File && x->fd >= 0) close(x->fd);
  if (x->kind == HKind::Find && x->dir) closedir(x->dir);
  if (x->kind == HKind::Map && x->fd >= 0) close(x->fd);
  if (x->kind == HKind::Thread && !x->joined) { pthread_detach(x->th); x->joined = true; }
  delete x; return TRUE;
}

DWORD WINAPI GetFileAttributesW(LPCWSTR path) {
  struct stat st{};
  if (stat(Narrow(path).c_str(), &st) != 0) { SetLastError(ErrnoToWin(errno)); return INVALID_FILE_ATTRIBUTES; }
  return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
BOOL WINAPI GetFileAttributesExW(LPCWSTR path, int, WIN32_FILE_ATTRIBUTE_DATA* out) {
  struct stat st{};
  if (!out || stat(Narrow(path).c_str(), &st) != 0) { SetLastError(ErrnoToWin(errno)); return FALSE; }
  out->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
  FileTimeFromTimespec(st.st_ctim, out->ftCreationTime);
  FileTimeFromTimespec(st.st_atim, out->ftLastAccessTime);
  FileTimeFromTimespec(st.st_mtim, out->ftLastWriteTime);
  out->nFileSizeLow = (DWORD)st.st_size; out->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
  return TRUE;
}
BOOL WINAPI CreateDirectoryW(LPCWSTR path, void*) {
  std::string p = Narrow(path);
  if (mkdir(p.c_str(), 0755) == 0 || errno == EEXIST) return TRUE;
  // Create parents.
  for (size_t i = 1; i < p.size(); ++i) if (p[i] == '/') { std::string d = p.substr(0, i); mkdir(d.c_str(), 0755); }
  if (mkdir(p.c_str(), 0755) == 0 || errno == EEXIST) return TRUE;
  SetLastError(ErrnoToWin(errno)); return FALSE;
}
HANDLE WINAPI CreateFileW(LPCWSTR path, DWORD access, DWORD, void*, DWORD disp, DWORD, HANDLE) {
  std::string p = Narrow(path);
  int flags = 0;
  if ((access & GENERIC_READ) && (access & GENERIC_WRITE)) flags = O_RDWR;
  else if (access & GENERIC_WRITE) flags = O_WRONLY;
  else flags = O_RDONLY;
  if (disp == CREATE_ALWAYS) flags |= O_CREAT | O_TRUNC;
  else if (disp == CREATE_NEW) flags |= O_CREAT | O_EXCL;
  else if (disp == OPEN_ALWAYS) flags |= O_CREAT;
  else if (disp == TRUNCATE_EXISTING) flags |= O_TRUNC;
  int fd = open(p.c_str(), flags, 0644);
  if (fd < 0) { SetLastError(ErrnoToWin(errno)); return INVALID_HANDLE_VALUE; }
  HANDLE h = NewH(HKind::File); H(h)->fd = fd; return h;
}
static bool FileIo(HANDLE h, void* buf, DWORD n, LPDWORD got, OVERLAPPED* ov, bool writing) {
  Handle* x = H(h); if (!x || x->kind != HKind::File) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
  ssize_t r;
  if (ov) {
    off_t off = ((off_t)ov->OffsetHigh << 32) | ov->Offset;
    r = writing ? pwrite(x->fd, buf, n, off) : pread(x->fd, buf, n, off);
  } else r = writing ? ::write(x->fd, buf, n) : ::read(x->fd, buf, n);
  if (r < 0) { SetLastError(ErrnoToWin(errno)); if (got) *got = 0; return FALSE; }
  if (got) *got = (DWORD)r;
  return TRUE;
}
BOOL WINAPI ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, OVERLAPPED* ov) { return FileIo(h, buf, n, got, ov, false); }
BOOL WINAPI WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD put, OVERLAPPED* ov) { return FileIo(h, (void*)buf, n, put, ov, true); }
BOOL WINAPI FlushFileBuffers(HANDLE h) { Handle* x = H(h); return x && x->fd >= 0 && fsync(x->fd) == 0; }
DWORD WINAPI GetFileSize(HANDLE h, LPDWORD hi) {
  Handle* x = H(h); struct stat st{};
  if (!x || fstat(x->fd, &st) != 0) return INVALID_FILE_SIZE;
  if (hi) *hi = (DWORD)((uint64_t)st.st_size >> 32);
  return (DWORD)st.st_size;
}
BOOL WINAPI SetFilePointerEx(HANDLE h, LARGE_INTEGER d, LARGE_INTEGER* out, DWORD method) {
  Handle* x = H(h); if (!x) return FALSE;
  int whence = method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : SEEK_SET;
  off_t r = lseek(x->fd, (off_t)d.QuadPart, whence);
  if (r < 0) return FALSE;
  if (out) out->QuadPart = r;
  return TRUE;
}
BOOL WINAPI SetEndOfFile(HANDLE h) {
  Handle* x = H(h); if (!x) return FALSE;
  off_t pos = lseek(x->fd, 0, SEEK_CUR);
  return pos >= 0 && ftruncate(x->fd, pos) == 0;
}

static bool FillFind(Handle* x, WIN32_FIND_DATAW* fd) {
  while (dirent* e = readdir(x->dir)) {
    if (fnmatch(x->pattern.c_str(), e->d_name, 0) != 0) continue;
    std::string full = x->dirpath + "/" + e->d_name;
    struct stat st{}; stat(full.c_str(), &st);
    *fd = {};
    fd->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    FileTimeFromTimespec(st.st_ctim, fd->ftCreationTime);
    FileTimeFromTimespec(st.st_atim, fd->ftLastAccessTime);
    FileTimeFromTimespec(st.st_mtim, fd->ftLastWriteTime);
    fd->nFileSizeLow = (DWORD)st.st_size; fd->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
    Widen(e->d_name, fd->cFileName, MAX_PATH);
    return true;
  }
  SetLastError(ERROR_NO_MORE_FILES); return false;
}
HANDLE WINAPI FindFirstFileW(LPCWSTR pattern, WIN32_FIND_DATAW* fd) {
  std::string p = Narrow(pattern);
  auto slash = p.find_last_of('/');
  std::string dir = slash == std::string::npos ? "." : p.substr(0, slash);
  std::string pat = slash == std::string::npos ? p : p.substr(slash + 1);
  DIR* d = opendir(dir.c_str());
  if (!d) { SetLastError(ErrnoToWin(errno)); return INVALID_HANDLE_VALUE; }
  HANDLE h = NewH(HKind::Find); Handle* x = H(h); x->dir = d; x->dirpath = dir; x->pattern = pat;
  if (!FillFind(x, fd)) { CloseHandle(h); return INVALID_HANDLE_VALUE; }
  return h;
}
BOOL WINAPI FindNextFileW(HANDLE h, WIN32_FIND_DATAW* fd) {
  Handle* x = H(h); if (!x || x->kind != HKind::Find) return FALSE;
  return FillFind(x, fd) ? TRUE : FALSE;
}
BOOL WINAPI FindClose(HANDLE h) { return CloseHandle(h); }

HANDLE WINAPI CreateFileMappingW(HANDLE, void*, DWORD, DWORD hi, DWORD lo, LPCWSTR) {
  size_t sz = ((size_t)hi << 32) | lo;
  int fd = (int)syscall(SYS_memfd_create, "fable3-guest", 0);
  if (fd < 0 || ftruncate(fd, (off_t)sz) != 0) { SetLastError(ErrnoToWin(errno)); return nullptr; }
  HANDLE h = NewH(HKind::Map); H(h)->fd = fd; H(h)->map_size = sz; return h;
}
LPVOID WINAPI MapViewOfFileEx(HANDLE map, DWORD, DWORD hi, DWORD lo, SIZE_T n, LPVOID base) {
  Handle* x = H(map); if (!x || x->kind != HKind::Map) return nullptr;
  off_t off = ((off_t)hi << 32) | lo;
  int flags = MAP_SHARED | (base ? MAP_FIXED_NOREPLACE : 0);
  void* p = mmap(base, n, PROT_READ | PROT_WRITE, flags, x->fd, off);
  if (p == MAP_FAILED) { SetLastError(ErrnoToWin(errno)); return nullptr; }
  if (base && p != base) { munmap(p, n); return nullptr; }
  {
    std::lock_guard lk(g_view_mu);
    g_views[(uintptr_t)p] = n;
  }
  return p;
}
BOOL WINAPI UnmapViewOfFile(LPCVOID p) {
  size_t n = 0;
  {
    std::lock_guard lk(g_view_mu);
    auto it = g_views.find((uintptr_t)p);
    if (it == g_views.end()) return FALSE;
    n = it->second;
    g_views.erase(it);
  }
  return munmap((void*)p, n) == 0;
}
LPVOID WINAPI VirtualAlloc(LPVOID p, SIZE_T n, DWORD type, DWORD prot) {
  if (!p) {
    void* m = mmap(nullptr, n, Prot(prot), MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED) { SetLastError(ErrnoToWin(errno)); return nullptr; }
    return m;
  }
  if (type & MEM_COMMIT) {
    if (mprotect(p, n, Prot(prot)) != 0) { SetLastError(ErrnoToWin(errno)); return nullptr; }
  }
  return p;
}
BOOL WINAPI VirtualFree(LPVOID p, SIZE_T n, DWORD type) {
  if (type & MEM_DECOMMIT) { madvise(p, n, MADV_DONTNEED); mprotect(p, n, PROT_NONE); }
  if (type & MEM_RELEASE) munmap(p, n);
  return TRUE;
}
BOOL WINAPI VirtualProtect(LPVOID p, SIZE_T n, DWORD prot, PDWORD old) {
  if (old) *old = PAGE_READWRITE;
  if (mprotect(p, n, Prot(prot)) != 0) { SetLastError(ErrnoToWin(errno)); return FALSE; }
  return TRUE;
}
SIZE_T WINAPI VirtualQuery(LPCVOID p, MEMORY_BASIC_INFORMATION* m, SIZE_T) {
  if (!m) return 0;
  *m = {}; m->BaseAddress = (PVOID)((uintptr_t)p & ~uintptr_t(4095)); m->RegionSize = 4096;
  m->State = MEM_COMMIT; m->Protect = PAGE_READWRITE; m->Type = 0x20000;
  return sizeof *m;
}

HANDLE WINAPI CreateThread(void*, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD, LPDWORD id) {
  pthread_attr_t attr; pthread_attr_init(&attr);
  if (stack) pthread_attr_setstacksize(&attr, stack < (8u << 20) ? (8u << 20) : stack);
  else pthread_attr_setstacksize(&attr, 8u << 20);
  HANDLE h = NewH(HKind::Thread); Handle* x = H(h);
  auto* pack = new std::pair<LPTHREAD_START_ROUTINE, LPVOID>(fn, arg);
  if (pthread_create(&x->th, &attr, ThreadMain, pack) != 0) { delete pack; CloseHandle(h); pthread_attr_destroy(&attr); return nullptr; }
  pthread_attr_destroy(&attr);
  if (id) *id = (DWORD)x->th;
  return h;
}
DWORD WINAPI WaitForSingleObject(HANDLE h, DWORD ms) {
  Handle* x = H(h); if (!x) return WAIT_FAILED;
  if (x->kind == HKind::Thread) {
    if (ms == INFINITE) { void* rc = nullptr; pthread_join(x->th, &rc); x->joined = true; x->exit_code = (DWORD)(uintptr_t)rc; return WAIT_OBJECT_0; }
    return WAIT_TIMEOUT;
  }
  std::unique_lock lk(x->mu);
  auto pred = [&] { return x->kind == HKind::Sem ? x->sem > 0 : x->signaled; };
  if (ms == INFINITE) x->cv.wait(lk, pred);
  else if (!x->cv.wait_for(lk, std::chrono::milliseconds(ms), pred)) return WAIT_TIMEOUT;
  if (x->kind == HKind::Sem) --x->sem;
  else if (!x->manual) x->signaled = false;
  return WAIT_OBJECT_0;
}
DWORD WINAPI WaitForMultipleObjects(DWORD n, const HANDLE* hs, BOOL wait_all, DWORD ms) {
  auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms == INFINITE ? 0 : ms);
  for (;;) {
    if (wait_all) {
      bool all = true;
      for (DWORD i = 0; i < n; ++i) {
        Handle* x = H(hs[i]); if (!x) return WAIT_FAILED;
        std::lock_guard lk(x->mu);
        if (x->kind == HKind::Sem ? x->sem <= 0 : !x->signaled) all = false;
      }
      if (all) {
        for (DWORD i = 0; i < n; ++i) WaitForSingleObject(hs[i], 0);
        return WAIT_OBJECT_0;
      }
    } else {
      for (DWORD i = 0; i < n; ++i) {
        DWORD r = WaitForSingleObject(hs[i], 0);
        if (r == WAIT_OBJECT_0) return WAIT_OBJECT_0 + i;
      }
    }
    if (ms != INFINITE && std::chrono::steady_clock::now() >= deadline) return WAIT_TIMEOUT;
    Sleep(1);
  }
}
HANDLE WINAPI CreateEventW(void*, BOOL manual, BOOL initial, LPCWSTR) {
  HANDLE h = NewH(HKind::Event); H(h)->manual = manual; H(h)->signaled = initial; return h;
}
BOOL WINAPI SetEvent(HANDLE h) { Handle* x = H(h); if (!x) return FALSE; std::lock_guard lk(x->mu); x->signaled = true; x->cv.notify_all(); return TRUE; }
BOOL WINAPI ResetEvent(HANDLE h) { Handle* x = H(h); if (!x) return FALSE; std::lock_guard lk(x->mu); x->signaled = false; return TRUE; }
HANDLE WINAPI CreateSemaphoreW(void*, LONG init, LONG max, LPCWSTR) {
  HANDLE h = NewH(HKind::Sem); H(h)->sem = init; H(h)->sem_max = max; return h;
}
BOOL WINAPI ReleaseSemaphore(HANDLE h, LONG n, LONG* prev) {
  Handle* x = H(h); if (!x) return FALSE;
  std::lock_guard lk(x->mu); if (prev) *prev = x->sem; x->sem += n; if (x->sem > x->sem_max) x->sem = x->sem_max;
  x->cv.notify_all(); return TRUE;
}
BOOL WINAPI WaitOnAddress(volatile VOID* addr, PVOID cmp, SIZE_T n, DWORD ms) {
  if (n != 4) { Sleep(ms == INFINITE ? 1 : ms); return TRUE; }
  uint32_t expect; memcpy(&expect, cmp, 4);
  timespec ts{}; ts.tv_nsec = (ms == INFINITE ? 50 : ms) * 1000000L;
  syscall(SYS_futex, (int*)addr, FUTEX_WAIT_PRIVATE, (int)expect, &ts, nullptr, 0);
  return TRUE;
}
void WINAPI WakeByAddressAll(PVOID addr) { syscall(SYS_futex, (int*)addr, FUTEX_WAKE_PRIVATE, INT32_MAX, nullptr, nullptr, 0); }
void WINAPI Sleep(DWORD ms) {
  if (!ms) { sched_yield(); return; }
  timespec ts{(time_t)(ms / 1000), (long)(ms % 1000) * 1000000L}; nanosleep(&ts, nullptr);
}
BOOL WINAPI SwitchToThread(void) { sched_yield(); return TRUE; }
ULONGLONG WINAPI GetTickCount64(void) {
  timespec ts{}; clock_gettime(CLOCK_MONOTONIC, &ts);
  return (ULONGLONG)ts.tv_sec * 1000ull + (ULONGLONG)ts.tv_nsec / 1000000ull;
}
DWORD WINAPI GetTickCount(void) { return (DWORD)GetTickCount64(); }
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER* c) {
  timespec ts{}; clock_gettime(CLOCK_MONOTONIC, &ts);
  c->QuadPart = (LONGLONG)ts.tv_sec * 1000000000LL + ts.tv_nsec; return TRUE;
}
BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER* f) { f->QuadPart = 1000000000LL; return TRUE; }
void WINAPI GetSystemTimeAsFileTime(FILETIME* ft) {
  timespec ts{}; clock_gettime(CLOCK_REALTIME, &ts); FileTimeFromTimespec(ts, *ft);
}
BOOL WINAPI SystemTimeToFileTime(const SYSTEMTIME* st, FILETIME* ft) {
  if (!st || !ft) return FALSE;
  tm t{};
  t.tm_year = st->wYear - 1900; t.tm_mon = st->wMonth - 1; t.tm_mday = st->wDay;
  t.tm_hour = st->wHour; t.tm_min = st->wMinute; t.tm_sec = st->wSecond;
  time_t sec = timegm(&t);
  if (sec < 0) return FALSE;
  uint64_t v = (uint64_t)sec * 10000000ull + (uint64_t)st->wMilliseconds * 10000ull + 116444736000000000ull;
  ft->dwLowDateTime = (DWORD)v; ft->dwHighDateTime = (DWORD)(v >> 32);
  return TRUE;
}
BOOL WINAPI FileTimeToSystemTime(const FILETIME* ft, SYSTEMTIME* st) {
  if (!ft || !st) return FALSE;
  uint64_t v = ((uint64_t)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
  if (v < 116444736000000000ull) return FALSE;
  v -= 116444736000000000ull;
  time_t sec = (time_t)(v / 10000000ull);
  tm t{}; gmtime_r(&sec, &t);
  *st = {};
  st->wYear = (WORD)(t.tm_year + 1900); st->wMonth = (WORD)(t.tm_mon + 1); st->wDay = (WORD)t.tm_mday;
  st->wDayOfWeek = (WORD)t.tm_wday; st->wHour = (WORD)t.tm_hour; st->wMinute = (WORD)t.tm_min; st->wSecond = (WORD)t.tm_sec;
  st->wMilliseconds = (WORD)((v / 10000ull) % 1000ull);
  return TRUE;
}
DWORD WINAPI GetCurrentThreadId(void) { return (DWORD)syscall(SYS_gettid); }
HANDLE WINAPI GetCurrentThread(void) { return (HANDLE)(uintptr_t)pthread_self(); }
HANDLE WINAPI GetCurrentProcess(void) { return (HANDLE)(uintptr_t)getpid(); }
HMODULE WINAPI GetModuleHandleW(LPCWSTR) {
  Dl_info info{};
  if (dladdr((void*)&GetModuleHandleW, &info) && info.dli_fbase) return (HMODULE)info.dli_fbase;
  return (HMODULE)(uintptr_t)0x400000;
}
DWORD WINAPI GetModuleFileNameW(HMODULE, LPWSTR out, DWORD n) {
  char buf[4096]; ssize_t k = readlink("/proc/self/exe", buf, sizeof buf - 1);
  if (k < 0) return 0; buf[k] = 0; Widen(buf, out, n); return (DWORD)wcslen(out);
}
DWORD WINAPI GetEnvironmentVariableW(LPCWSTR name, LPWSTR out, DWORD n) {
  const char* v = getenv(Narrow(name).c_str());
  if (!v) return 0;
  if (out && n) Widen(v, out, n);
  return (DWORD)strlen(v);
}
BOOL WINAPI ReadProcessMemory(HANDLE, LPCVOID src, LPVOID dst, SIZE_T n, SIZE_T* got) {
  memcpy(dst, src, n); if (got) *got = n; return TRUE;
}
void WINAPI ExitProcess(UINT code) { _exit((int)code); }
void WINAPI ExitThread(DWORD code) { pthread_exit((void*)(uintptr_t)code); }
DWORD WINAPI SuspendThread(HANDLE) { return (DWORD)-1; }
DWORD WINAPI ResumeThread(HANDLE) { return (DWORD)-1; }
BOOL WINAPI GetThreadContext(HANDLE, CONTEXT*) { return FALSE; }
BOOL WINAPI QueryThreadCycleTime(HANDLE, ULONG64* c) { if (c) *c = 0; return FALSE; }
HRESULT WINAPI SetThreadDescription(HANDLE, const wchar_t*) { return 0; }
int WINAPI WideCharToMultiByte(UINT, DWORD, LPCWCH src, int srclen, LPSTR dst, int dstlen, LPCSTR, BOOL*) {
  if (!src) return 0;
  int n = srclen < 0 ? (int)wcslen(src) : srclen;
  if (!dst || dstlen == 0) return n;
  int m = n < dstlen ? n : dstlen;
  for (int i = 0; i < m; ++i) dst[i] = (char)src[i];
  return m;
}
int WINAPI MessageBoxA(HWND, LPCSTR text, LPCSTR cap, UINT) { fprintf(stderr, "%s: %s\n", cap ? cap : "", text ? text : ""); return 1; }
void* WINAPI AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER h) {
  EnsureSegv(); std::lock_guard lk(g_veh_mu); g_veh.push_back(h); return (void*)h;
}
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) {
  EnsureSegv(); auto* prev = g_unhandled; g_unhandled = f; return prev;
}

HMODULE WINAPI LoadLibraryW(LPCWSTR name) {
  std::string n = Narrow(name);
  if (n.find("xinput") != std::string::npos) return (HMODULE)(uintptr_t)0x58494E50;
  return nullptr;
}
void* WINAPI GetProcAddress(HMODULE m, LPCSTR name) {
  if ((uintptr_t)m == 0x58494E50) {
    if (!strcmp(name, "XInputGetState")) return (void*)&XInputGetState;
    if (!strcmp(name, "XInputSetState")) return (void*)&XInputSetState;
  }
  return nullptr;
}
SHORT WINAPI GetAsyncKeyState(int vk) { PumpSdl(); return (g_keys[vk & 255] & 0x80) ? (SHORT)0x8000 : 0; }
HWND WINAPI GetForegroundWindow(void) {
  if (!g_win) return nullptr;
  SDL_WindowFlags f = SDL_GetWindowFlags(g_win);
  return (f & SDL_WINDOW_INPUT_FOCUS) ? (HWND)g_win : nullptr;
}
BOOL WINAPI GetClientRect(HWND, RECT* r) {
  if (!g_win || !r) return FALSE;
  int w = 0, h = 0; SDL_GetWindowSize(g_win, &w, &h);
  r->left = r->top = 0; r->right = w; r->bottom = h; return TRUE;
}
BOOL WINAPI ClientToScreen(HWND, POINT* p) {
  if (!g_win || !p) return FALSE;
  int x = 0, y = 0; SDL_GetWindowPosition(g_win, &x, &y); p->x += x; p->y += y; return TRUE;
}
BOOL WINAPI GetCursorPos(POINT* p) { PumpSdl(); if (!p) return FALSE; p->x = g_mx; p->y = g_my; ClientToScreen(nullptr, p); return TRUE; }
BOOL WINAPI ScreenToClient(HWND, POINT* p) {
  if (!g_win || !p) return FALSE;
  int x = 0, y = 0; SDL_GetWindowPosition(g_win, &x, &y); p->x -= x; p->y -= y; return TRUE;
}
BOOL WINAPI ClipCursor(const RECT*) { return TRUE; }
HCURSOR WINAPI SetCursor(HCURSOR) {
  if (g_win) { SDL_HideCursor(); SDL_SetWindowRelativeMouseMode(g_win, true); }
  return nullptr;
}
HCURSOR WINAPI LoadCursor(LPCWSTR, LPCWSTR) {
  if (g_win) { SDL_SetWindowRelativeMouseMode(g_win, false); SDL_ShowCursor(); }
  return (HCURSOR)1;
}

BOOL WINAPI RegisterClassW(const WNDCLASSW* wc) { g_proc = wc ? wc->lpfnWndProc : nullptr; return TRUE; }
HWND WINAPI CreateWindowW(LPCWSTR, LPCWSTR title, DWORD, int, int, int w, int h, HWND, HANDLE, HINSTANCE, LPVOID) {
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) return nullptr;
  setenv("DXVK_WSI_DRIVER", "SDL3", 1);
  std::string t = title ? Narrow(title) : "Fable III";
  g_win = SDL_CreateWindow(t.c_str(), w > 0 ? w : 1280, h > 0 ? h : 720, SDL_WINDOW_RESIZABLE);
  return (HWND)g_win;
}
BOOL WINAPI ShowWindow(HWND, int) { if (g_win) SDL_ShowWindow(g_win); return TRUE; }
BOOL WINAPI DestroyWindow(HWND) { g_quit = true; PushMsg(WM_DESTROY); return TRUE; }
BOOL WINAPI PeekMessageW(MSG* msg, HWND, UINT, UINT, UINT) {
  PumpSdl();
  if (g_msgs.empty()) return FALSE;
  if (msg) *msg = g_msgs.front();
  g_msgs.erase(g_msgs.begin());
  return TRUE;
}
BOOL WINAPI TranslateMessage(const MSG*) { return TRUE; }
LRESULT WINAPI DispatchMessageW(const MSG* m) {
  if (g_proc && m) return g_proc(m->hwnd, m->message, m->wParam, m->lParam);
  return 0;
}
LRESULT WINAPI DefWindowProcW(HWND, UINT, WPARAM, LPARAM) { return 0; }
void* WINAPI RtlLookupFunctionEntry(DWORD64, DWORD64*, void*) { return nullptr; }
void WINAPI RtlVirtualUnwind(DWORD, DWORD64, DWORD64, void*, CONTEXT*, void**, DWORD64*, void*) {}
BOOL WINAPI SetWindowTextW(HWND, LPCWSTR title) { if (g_win && title) SDL_SetWindowTitle(g_win, Narrow(title).c_str()); return TRUE; }
LONG_PTR WINAPI GetWindowLongPtrW(HWND, int) { return WS_OVERLAPPEDWINDOW; }
LONG_PTR WINAPI SetWindowLongPtrW(HWND, int, LONG_PTR v) { return v; }
BOOL WINAPI SetWindowPos(HWND, HWND, int, int, int w, int h, UINT) { if (g_win && w > 0 && h > 0) SDL_SetWindowSize(g_win, w, h); return TRUE; }
BOOL WINAPI AdjustWindowRect(RECT* r, DWORD, BOOL) { if (r) { r->right += 16; r->bottom += 39; } return TRUE; }
HMONITOR WINAPI MonitorFromWindow(HWND, DWORD) { return (HMONITOR)(uintptr_t)SDL_GetPrimaryDisplay(); }
BOOL WINAPI EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW* dm) {
  if (!dm) return FALSE;
  dm->dmDisplayFrequency = 60;
  SDL_DisplayID id = SDL_GetPrimaryDisplay();
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(id);
  if (mode && mode->refresh_rate > 1.f) dm->dmDisplayFrequency = (DWORD)(mode->refresh_rate + 0.5f);
  return TRUE;
}
BOOL WINAPI GetMonitorInfoW(HMONITOR, MONITORINFO* mi) {
  if (!mi) return FALSE;
  SDL_Rect b{}; SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &b);
  mi->rcMonitor = {b.x, b.y, b.x + b.w, b.y + b.h}; mi->rcWork = mi->rcMonitor; return TRUE;
}
BOOL WINAPI RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT) { return TRUE; }
UINT WINAPI GetRawInputData(HRAWINPUT, UINT, LPVOID data, UINT* size, UINT) {
  if (!data) { if (size) *size = sizeof(RAWINPUT); return 0; }
  if (size && *size >= sizeof(RAWINPUT)) { memcpy(data, &g_raw, sizeof g_raw); g_raw_pending = false; return sizeof g_raw; }
  return (UINT)-1;
}

HDC WINAPI GetDC(HWND) { return nullptr; }  // GDI text is Windows-only; shader progress still logs.
int WINAPI ReleaseDC(HWND, HDC) { return 1; }
HFONT WINAPI CreateFontW(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR) { return (HFONT)1; }
HGDIOBJ WINAPI SelectObject(HDC, HGDIOBJ h) { return h; }
int WINAPI SetBkMode(HDC, int) { return 0; }
COLORREF WINAPI SetTextColor(HDC, COLORREF c) { return c; }
int WINAPI DrawTextW(HDC, LPCWSTR, int, RECT*, UINT) { return 0; }
BOOL WINAPI DeleteObject(HGDIOBJ) { return TRUE; }
HBRUSH WINAPI CreateSolidBrush(COLORREF) { return (HBRUSH)1; }
int WINAPI FillRect(HDC, const RECT*, HBRUSH) { return 0; }
HDC WINAPI CreateCompatibleDC(HDC) { return nullptr; }
HBITMAP WINAPI CreateDIBSection(HDC, const BITMAPINFO*, UINT, void** bits, HANDLE, DWORD) { if (bits) *bits = nullptr; return nullptr; }
BOOL WINAPI GdiFlush(void) { return TRUE; }
BOOL WINAPI DeleteDC(HDC) { return TRUE; }

void WINAPI AcquireSRWLockExclusive(SRWLOCK* l) {
  if (!l->m) { l->m = new pthread_mutex_t; pthread_mutex_init(l->m, nullptr); }
  pthread_mutex_lock(l->m);
}
void WINAPI ReleaseSRWLockExclusive(SRWLOCK* l) { if (l->m) pthread_mutex_unlock(l->m); }

void* _ReturnAddress(void) { return __builtin_return_address(0); }
wchar_t* _wgetenv(const wchar_t* name) {
  const char* v = getenv(Narrow(name).c_str());
  if (!v) return nullptr;
  thread_local wchar_t buf[512]; Widen(v, buf, 512); return buf;
}

HRESULT WINAPI SHGetFolderPathW(HWND, int, HANDLE, DWORD, LPWSTR out) {
  const char* home = getenv("HOME"); if (!home || !out) return E_FAIL;
  std::string docs = std::string(home) + "/Documents";
  mkdir(docs.c_str(), 0755);
  Widen(docs.c_str(), out, MAX_PATH);
  return 0;
}

DWORD WINAPI XInputGetState(DWORD user, XINPUT_STATE* st) {
  if (user != 0 || !st) return ERROR_DEVICE_NOT_CONNECTED;
  int n = 0; SDL_JoystickID* ids = SDL_GetGamepads(&n);
  if (!ids || n <= 0) { SDL_free(ids); return ERROR_DEVICE_NOT_CONNECTED; }
  SDL_Gamepad* pad = SDL_OpenGamepad(ids[0]); SDL_free(ids);
  if (!pad) return ERROR_DEVICE_NOT_CONNECTED;
  *st = {};
  auto btn = [&](SDL_GamepadButton b, WORD bit) { if (SDL_GetGamepadButton(pad, b)) st->Gamepad.wButtons |= bit; };
  btn(SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A); btn(SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B);
  btn(SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X); btn(SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y);
  btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER);
  btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER);
  btn(SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK); btn(SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START);
  btn(SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB); btn(SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB);
  btn(SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP); btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN);
  btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT); btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT);
  auto axis = [&](SDL_GamepadAxis a) { return (SHORT)SDL_GetGamepadAxis(pad, a); };
  st->Gamepad.sThumbLX = axis(SDL_GAMEPAD_AXIS_LEFTX);
  st->Gamepad.sThumbLY = (SHORT)-axis(SDL_GAMEPAD_AXIS_LEFTY);
  st->Gamepad.sThumbRX = axis(SDL_GAMEPAD_AXIS_RIGHTX);
  st->Gamepad.sThumbRY = (SHORT)-axis(SDL_GAMEPAD_AXIS_RIGHTY);
  st->Gamepad.bLeftTrigger = (BYTE)(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7);
  st->Gamepad.bRightTrigger = (BYTE)(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7);
  static DWORD packet = 1; st->dwPacketNumber = packet++;
  return ERROR_SUCCESS;
}
DWORD WINAPI XInputSetState(DWORD, XINPUT_VIBRATION*) { return ERROR_SUCCESS; }

}  // extern C
#endif
