#include <cstdio>
#include <windows.h>
int main(int n, char **v) {
  auto core = LoadLibraryW(L"vise_core.dll");
  auto run = core ? (int(__cdecl *)(const char *))GetProcAddress(core, "run") : nullptr;
  if (!run) {
    puts("no vise_core.dll");
    return 2;
  }
  int r = run(n > 1 ? v[1] : "");
  fflush(stdout);
  TerminateProcess(GetCurrentProcess(), r);
}
