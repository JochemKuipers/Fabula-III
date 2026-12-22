// Fable III native recomp: entry point.
#define NOMINMAX
#include "runtime/runtime.h"
#include "kernel/kernel.h"
#include <windows.h>
#ifdef _WIN32
#include <io.h>
#include <share.h>
#else
#include <unistd.h>
#include <cstdlib>
#endif
#include <cstdio>
#include <string>
#include <vector>

static std::wstring ExeDir() {
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring d = exe;
  auto slash = d.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : d.substr(0, slash);
}
static FILE* OpenBeside(const std::wstring& dir, const wchar_t* name, const char* mode) {
#ifdef _WIN32
  std::wstring p = dir + L"\\" + name;
  if (mode[0] == 'w') return _wfsopen(p.c_str(), L"w", _SH_DENYNO);
  return _wfopen(p.c_str(), L"r");
#else
  std::string p;
  for (wchar_t c : dir) p.push_back((char)c);
  p.push_back('/');
  for (const wchar_t* n = name; *n; ++n) p.push_back((char)*n);
  return fopen(p.c_str(), mode);
#endif
}

// nx_env.txt next to the exe: one NAME=VALUE per line, set as environment variables (diagnostic switches without
// touching the user's environment); '#' starts a comment. Loaded in the compiler init segment, before the static
// initializers of the other files read their getenv() switches.
#ifdef _WIN32
#pragma init_seg(compiler)
#endif
static std::vector<std::string> g_nx_env_lines;
static const bool g_nx_env_loaded = [] {
  std::wstring d = ExeDir();
  FILE* ef = OpenBeside(d, L"nx_env.txt", "r");
  if (!ef) return false;
  char line[512];
  while (fgets(line, sizeof line, ef)) {
    std::string l = line; while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
    if (l.empty() || l[0] == '#' || l.find('=') == std::string::npos) continue;
#ifdef _WIN32
    _putenv(l.c_str());
#else
    auto eq = l.find('=');
    setenv(l.substr(0, eq).c_str(), l.substr(eq + 1).c_str(), 1);
#endif
    g_nx_env_lines.push_back(l);
  }
  fclose(ef);
  return true;
}();

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv_utf8) {
  setenv("DXVK_WSI_DRIVER", "SDL3", 1);
  std::vector<std::wstring> wide;
  std::vector<wchar_t*> argv;
  for (int i = 0; i < argc; ++i) {
    std::wstring w;
    for (const unsigned char* p = (const unsigned char*)argv_utf8[i]; *p; ++p) w.push_back(*p);
    wide.push_back(std::move(w));
  }
  for (auto& w : wide) argv.push_back(w.data());
#endif
  std::wstring dir = ExeDir();
  // Log next to the exe so nothing needs to be redirected.
  // Shared-read so the file can be inspected while the game is still running.
  FILE* lf = OpenBeside(dir, L"fable3.log", "w");
  if (lf) {
#ifdef _WIN32
    _dup2(_fileno(lf), _fileno(stderr));
#else
    dup2(fileno(lf), fileno(stderr));
#endif
  }
  setvbuf(stderr, nullptr, _IONBF, 0);
  for (auto& l : g_nx_env_lines) fprintf(stderr, "nx: nx_env.txt: %s\n", l.c_str());
  SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e) -> LONG {
    fprintf(stderr, "nx: CRASH code %08lX at %p rva=%llX (access addr %p)\n", e->ExceptionRecord->ExceptionCode,
            e->ExceptionRecord->ExceptionAddress,
            (unsigned long long)((uintptr_t)e->ExceptionRecord->ExceptionAddress - (uintptr_t)GetModuleHandleW(nullptr)),
            e->ExceptionRecord->NumberParameters > 1 ? (void*)e->ExceptionRecord->ExceptionInformation[1] : nullptr);
    nx::LogCrashThread();
    if (e->ExceptionRecord->NumberParameters > 1) {
      MEMORY_BASIC_INFORMATION mbi{};
      VirtualQuery((void*)e->ExceptionRecord->ExceptionInformation[1], &mbi, sizeof mbi);
      fprintf(stderr, "nx: crash access type=%llu page state=%08lX protect=%08lX type=%08lX region_base=%p size=%llX\n",
              (unsigned long long)e->ExceptionRecord->ExceptionInformation[0], mbi.State, mbi.Protect, mbi.Type, mbi.BaseAddress,
              (unsigned long long)mbi.RegionSize);
    }
    fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
  });
  nx::RuntimeOptions opt;
  // --game <dir> (the launcher passes it); otherwise game\ next to the exe, else the development folder.
#ifdef _WIN32
  opt.game_dir = GetFileAttributesW((dir + L"\\game\\default.xex").c_str()) != INVALID_FILE_ATTRIBUTES
                     ? dir + L"\\game" : L"D:\\Games\\Xbox 360\\Fable 3\\Fable 3";
#else
  opt.game_dir = GetFileAttributesW((dir + L"/game/default.xex").c_str()) != INVALID_FILE_ATTRIBUTES
                     ? dir + L"/game" : dir + L"/../game";
#endif
  opt.user_dir = dir + L"\\user";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::wstring k = argv[i];
    if (k == L"--game") opt.game_dir = argv[i + 1];
    else if (k == L"--image") opt.image_path = argv[i + 1];
    else if (k == L"--user") opt.user_dir = argv[i + 1];
    else if (k == L"--language") nx::g_user_language = (uint32_t)wcstol(argv[i + 1], nullptr, 10);
  }
  if (!nx::RuntimeInit(opt)) return 1;
  return nx::RuntimeRun();
}
