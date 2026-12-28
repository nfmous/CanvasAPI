// Says once per start which mods have a newer version on GitHub. Part of the menu plugin, for
// CanvasAPI itself and for every mod that calls canvasapi_update. All it asks is
// https://github.com/<owner>/<project>/releases/latest, which answers with the name of that release.
// Included by menu.cpp, inside its namespace.
#pragma once
namespace updates {
constexpr float ShowTime = 10;
constexpr size_t Most = 64; // mods
struct Mod {
  string name, have, path, shown, latest;
  bool answered = false, newer = false, told = false;
};
mutex lock; // everything below
vector<unique_ptr<Mod>> mods;
vector<string> notes; // for the log
bool working = false;
atomic<bool> stopping{false};

// The part of a name such as v1.2.0 that counts, or nothing.
string version(const string &s) {
  const size_t from = s.find_first_of("0123456789");
  if (from == string::npos)
    return {};
  size_t to = from;
  while (to < s.size() && to - from < 32 && (isalnum(uint8_t(s[to])) || strchr(".-+", s[to])))
    ++to;
  return s.substr(from, to - from);
}
bool isNewer(const string &latest, const string &have) {
  const char *a = latest.c_str(), *b = have.c_str();
  auto number = [](const char *&p) {
    int v = 0;
    for (; *p >= '0' && *p <= '9'; ++p)
      v = min(v, 99999999) * 10 + *p - '0';
    if (*p == '.' && p[1] >= '0' && p[1] <= '9')
      ++p;
    return v;
  };
  auto more = [](const char *p) { return *p >= '0' && *p <= '9'; };
  while (more(a) || more(b)) { // a part that is not there counts as 0
    const int x = more(a) ? number(a) : 0, y = more(b) ? number(b) : 0;
    if (x != y)
      return x > y;
  }
  return *b == '-' && *a != '-'; // 1.2.0 comes after 1.2.0-beta
}
// owner/project, from https://github.com/owner/project and longer addresses in it.
string project(const string &url) {
  const string start = "https://github.com/";
  if (url.compare(0, start.size(), start))
    return {};
  string s = url.substr(start.size());
  const size_t slash = s.find('/');
  if (slash == string::npos || !slash)
    return {};
  s = s.substr(0, s.find_first_of("/?#", slash + 1));
  if (s.size() > 4 && !s.compare(s.size() - 4, 4, ".git"))
    s.resize(s.size() - 4);
  for (size_t i = 0; i < s.size(); ++i)
    if (i != slash && !isalnum(uint8_t(s[i])) && !strchr("._-", s[i]))
      return {};
  return s.size() > slash + 1 && s.size() < 150 ? s : string();
}
// Any thread, as often as it likes: a mod is looked up once per start.
void ask(const char *name, const char *have, const char *url) {
  if (!name || !*name || !have || !url)
    return;
  string n = string(name).substr(0, 48);
  for (auto &c : n)
    if (uint8_t(c) < 32)
      c = ' ';
  lock_guard<mutex> l(lock);
  for (auto &m : mods)
    if (m->name == n)
      return;
  if (mods.size() >= Most)
    return;
  auto m = make_unique<Mod>();
  m->name = n, m->have = version(have), m->path = project(url), m->shown = "github.com/" + m->path;
  if (m->have.empty() || m->path.empty()) {
    m->answered = true;
    notes.push_back("cannot check " + n +
                    " for updates: it needs a version such as 1.2.0 and a https://github.com address");
  }
  mods.push_back(move(m));
}
// The name of the latest release, or nothing: no connection, no such project, no release yet.
string latest(HINTERNET session, const string &project) {
  wstring path = L"/" + wstring(project.begin(), project.end()) + L"/releases/latest";
  string tag;
  for (int step = 0; step < 3 && tag.empty() && !path.empty();
       ++step) { // a renamed project answers with its new address
    wstring to;
    HINTERNET site = WinHttpConnect(session, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET request = site ? WinHttpOpenRequest(site, L"HEAD", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                                  WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                             : nullptr;
    if (request) {
      DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
      WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
      wchar_t place[1024];
      DWORD bytes = sizeof place;
      if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
          WinHttpReceiveResponse(request, nullptr) &&
          WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, place, &bytes,
                              WINHTTP_NO_HEADER_INDEX))
        to = place;
      WinHttpCloseHandle(request);
    }
    if (site)
      WinHttpCloseHandle(site);
    path.clear();
    const wstring home = L"https://github.com/", mark = L"/releases/tag/", again = L"/releases/latest";
    if (to.compare(0, home.size(), home))
      break;
    if (const size_t at = to.find(mark); at != wstring::npos) {
      for (wchar_t c : to.substr(at + mark.size()))
        tag += c < 128 ? char(c) : '?';
    } else if (to.size() > again.size() && !to.compare(to.size() - again.size(), again.size(), again))
      path = to.substr(home.size() - 1);
  }
  return version(tag);
}
void work() {
  HINTERNET session =
      WinHttpOpen(L"CanvasAPI", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (session)
    WinHttpSetTimeouts(session, 5000, 5000, 5000, 5000);
  for (;;) {
    Mod *m = nullptr;
    {
      lock_guard<mutex> l(lock);
      for (auto &o : mods)
        if (!m && !o->answered)
          m = o.get(); // stays where it is
      if (!m || stopping) {
        working = false;
        break;
      }
    }
    const string found = session ? latest(session, m->path) : string();
    lock_guard<mutex> l(lock);
    m->answered = true, m->latest = found, m->newer = isNewer(found, m->have);
    notes.push_back(found.empty() ? "no answer about updates for " + m->name
                                  : m->name + " " + m->have + (m->newer ? " -> " + found : ", up to date"));
  }
  if (session)
    WinHttpCloseHandle(session);
}
template <class Say> void tick(Say say) {
  vector<string> now;
  {
    lock_guard<mutex> l(lock);
    now.swap(notes);
  }
  for (auto &n : now)
    say(n);
}
// Every frame: starts what was asked for, and passes on what was found.
void show() {
  lock_guard<mutex> l(lock);
  bool waiting = false, news = false;
  for (auto &m : mods)
    waiting |= !m->answered, news |= m->newer && !m->told;
  if (!(waiting && !working) && !news)
    return;
  auto *a = canvasapi::api();
  if (!a || !a->option("Updates", 0, 0))
    return;
  if (waiting && !working) {
    HMODULE pinned; // the thread may outlast the plugin
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&work, &pinned);
    try {
      working = true;
      thread(work).detach();
    } catch (...) { // no thread to be had: not worth trying again
      for (auto &m : mods)
        m->answered = true;
      working = false;
    }
  }
  for (auto &m : mods)
    if (m->newer && !m->told) {
      m->told = true;
      toasts::add(m->name.c_str(), (m->have + " -> " + m->latest).c_str(), ("Get updates @ " + m->shown).c_str(),
                  ShowTime, true);
    }
}
} // namespace updates
