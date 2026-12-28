// The mods that are loaded, for the menu, where the player picks the ones to ignore. Included once by host.cpp.
// Also those that do not use VISE: they are never moved, but the list should be complete.
#pragma once
namespace mods {
struct Mod {
  string file;
  int kind; // as in canvasapi_mod
};
// Whether a file on the way in needs this other file, by its list of imports.
bool imports(const unsigned char *b, const char *dll) {
  auto nt = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
  auto &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if (!dir.VirtualAddress)
    return false;
  for (auto d = (const IMAGE_IMPORT_DESCRIPTOR *)(b + dir.VirtualAddress); d->Name; d++)
    if (!_stricmp((const char *)b + d->Name, dll))
      return true;
  return false;
}
// CanvasAPI and the parts of the loader are no mods to choose about.
bool own(const string &n) {
  return n.find("canvasapi") != string::npos || n.rfind("vise-", 0) == 0 || n == "vise_core.dll" ||
         n == capture::InputHook;
}
void add(vector<Mod> &out, const fs::path &file, int kind) {
  try {
    const string name = file.filename().u8string(), n = lower(name);
    if (!own(n) && none_of(out.begin(), out.end(), [&](auto &m) { return lower(m.file) == n; }))
      out.push_back({name, kind});
  } catch (...) { // a name that is not valid text
  }
}
void scripts(vector<Mod> &out, const fs::path &folder) {
  error_code bad;
  for (fs::directory_iterator it(folder, bad), end; !bad && it != end; it.increment(bad))
    if (_wcsicmp(it->path().extension().c_str(), L".luau") == 0)
      add(out, it->path(), 1);
}
// Looks at the program and the folders. Not under the lock: Windows has one of its own for this.
vector<Mod> loaded() {
  vector<Mod> out;
  static HMODULE all[2048];
  DWORD bytes = 0;
  if (K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &bytes))
    for (DWORD i = 0; i < min<DWORD>(bytes / sizeof(HMODULE), 2048); i++) {
      HMODULE m = nullptr; // held, in case it is being unloaded
      if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)all[i], &m))
        continue;
      const auto path = pathOf(m);
      const bool asi = _wcsicmp(path.extension().c_str(), L".asi") == 0, vise = realProc(m, "vise_plugin_init");
      if (asi || vise || imports((const unsigned char *)m, capture::InputHook))
        add(out, path, vise ? 0 : 2);
      FreeLibrary(m);
    }
  const auto root = ini.parent_path().parent_path();
  scripts(out, root / L"scripts");
  error_code bad;
  for (fs::directory_iterator it(root / L"packages", bad), end; !bad && it != end; it.increment(bad))
    scripts(out, it->path() / L"scripts");
  return out;
}
bool scriptName(const string &n) { return n.size() > 5 && !n.compare(n.size() - 5, 5, ".luau"); }
int32_t __cdecl list(canvasapi_mod *out, int32_t room, int32_t look) {
  static mutex one; // guards what was found
  static vector<Mod> found;
  lock_guard<mutex> l(one);
  if (look)
    found = loaded();
  auto all = found;
  lock_guard<recursive_mutex> lock(gate);
  auto extra = [&](const string &file, int kind) {
    const string n = lower(file);
    if (!n.empty() && !own(n) && none_of(all.begin(), all.end(), [&](auto &m) { return lower(m.file) == n; }))
      all.push_back({file, kind});
  };
  for (auto &o : capture::owners) // drawn by something found nowhere, such as "Lua scripts" together
    if (o->drew && (!o->skip || o->ignored))
      extra(o->name, scriptName(lower(o->name)) || o->name == "Lua scripts" ? 1 : 0);
  const size_t here = all.size();
  for (auto &f : capture::ignored) // so that the choice can be taken back
    extra(f, scriptName(f) ? 1 : 0);
  int32_t n = 0;
  for (size_t i = 0; i < all.size() && n < room; i++) {
    auto &m = all[i];
    const string file = lower(m.file);
    auto &o = out[n++];
    o = {};
    strncpy_s(o.file, m.file.c_str(), _TRUNCATE);
    o.kind = m.kind;
    o.ignored = capture::ignored.count(file) != 0;
    const bool drew =
        any_of(capture::owners.begin(), capture::owners.end(), [&](auto &w) { return w->drew && lower(w->name) == file; });
    o.state = i >= here                                                         ? CANVASAPI_MOD_ABSENT
              : capture::claimed.count(file)                                    ? CANVASAPI_MOD_ASKS
              : m.kind == 2 || capture::menuHub(file) || !file.rfind("vise", 0) ? CANVASAPI_MOD_UNSEEN
              : drew                                                            ? CANVASAPI_MOD_DRAWS
                                                                                : CANVASAPI_MOD_QUIET;
  }
  return n;
}
void __cdecl ignore(const char *file, int32_t on) {
  if (!file || !*file)
    return;
  lock_guard<recursive_mutex> lock(gate);
  const string n = lower(file);
  if (on && capture::ignored.size() < 300)
    capture::ignored.insert(n);
  else if (!on)
    capture::ignored.erase(n);
  for (auto &o : capture::owners)
    o->ignored = capture::ignored.count(lower(o->name)) != 0;
  for (auto &e : layout.all)
    e->ignored = ignores(*e);
  changed();
}
} // namespace mods
