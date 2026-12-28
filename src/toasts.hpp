// Ready-made messages: a mod gives its name, a title and a text, and this draws them and remembers them for
// the history in the menu. Part of the menu plugin. Included by menu.cpp, inside its namespace.
#pragma once
namespace toasts {
constexpr size_t AtOnce = 5, Waiting = 64, Remembered = 100;
constexpr float Width = 400; // of the text at most, at 1080 lines
struct Line {
  string text;
  float size;
  int32_t weight;
  float bright;
};
struct Toast {
  string mod, title, text;
  bool update;       // a notice about a new version, which has its own setting
  double full, left; // seconds; the time runs only while it can be seen
  int slot = -1;
  float u = 0, w = 0, h = 0; // what the lines were made for, and their size
  vector<Line> lines;
};
struct Past {
  uint64_t number;
  string time, mod, title, text;
  uint64_t asked; // when last, for mods that say the same thing every frame
};
struct Slot { // a key for CanvasAPI. Taken in turns, so that a new message does not inherit an old one's place
  string key;
  canvasapi::Spot spot;
  bool used = false;
  Slot(int i) : key("canvasapi_toast_" + to_string(i)), spot(key.c_str(), "Message") { spot.options.toast = 1; }
};
constexpr int Slots = 16;
mutex lock; // everything below
deque<Toast> now;
deque<Past> past; // newest first
uint64_t counted = 0;
atomic<uint64_t> ticked{0};

// At most this many bytes, without cutting a character in two.
string cut(const string &s, size_t most) {
  if (s.size() <= most)
    return s;
  while (most && (uint8_t(s[most]) & 0xC0) == 0x80)
    --most;
  return s.substr(0, most);
}
string clean(const char *s, size_t most, bool lines) {
  string out = cut(s ? string(s, strnlen(s, most + 4)) : string(), most);
  for (auto &c : out)
    if (uint8_t(c) < 32 && !(lines && c == '\n'))
      c = ' ';
  return out;
}
// Any thread. seconds: 0 for as long as it takes to read, below 0 only for the history.
void add(const char *mod, const char *title, const char *text, float seconds, bool update = false) {
  Toast t{clean(mod, 48, false), clean(title, 120, false), clean(text, 400, true), update};
  if (t.mod.empty() || t.title.empty() && t.text.empty())
    return;
  auto *a = canvasapi::api();
  const bool show = !(seconds < 0) && (update || !a || a->option("Toasts", 0, 0));
  t.full = t.left = seconds > 0 ? min(seconds, 60.f) : clamp(3 + (t.title.size() + t.text.size()) * .06, 5., 12.);
  auto same = [&](auto &o) { return o.mod == t.mod && o.title == t.title && o.text == t.text; };
  const uint64_t at = GetTickCount64();
  lock_guard<mutex> l(lock);
  auto showing = find_if(now.begin(), now.end(), same);
  auto old = find_if(past.begin(), past.end(), same);
  const bool again = old != past.end() && at - old->asked < 1000;
  if (old != past.end())
    old->asked = at;
  if (showing != now.end()) { // the same again: it stays longer
    showing->left = showing->full;
    return;
  }
  if (!again) {
    SYSTEMTIME s;
    GetLocalTime(&s);
    char clock[8];
    snprintf(clock, sizeof clock, "%02d:%02d", s.wHour, s.wMinute);
    past.push_front({++counted, clock, t.mod, t.title, t.text, at});
    if (past.size() > Remembered)
      past.pop_back();
  }
  if (show && now.size() < Waiting)
    now.push_back(move(t));
}
vector<Past> history() {
  lock_guard<mutex> l(lock);
  return {past.begin(), past.end()};
}
size_t remembered() {
  lock_guard<mutex> l(lock);
  return past.size();
}
float width(const vise_draw_api_v1 *d, const string &s, float px, int32_t weight) {
  float w = 0, h = 0;
  d->measure_text_px(d->ctx, view(s.c_str()), px, weight, &w, &h);
  return w;
}
// The longest start of s that fits, in bytes; whole characters, and one at least.
size_t fits(const vise_draw_api_v1 *d, const string &s, float px, int32_t weight, float room) {
  if (width(d, s, px, weight) <= room)
    return s.size();
  size_t low = 0, high = s.size();
  while (high - low > 1) {
    const size_t mid = (low + high) / 2;
    (width(d, cut(s, mid), px, weight) <= room ? low : high) = mid;
  }
  low = cut(s, low).size();
  if (!low)
    for (low = 1; low < s.size() && (uint8_t(s[low]) & 0xC0) == 0x80;)
      ++low;
  return low;
}
string shorten(const vise_draw_api_v1 *d, const string &s, float px, int32_t weight, float room) {
  const size_t all = fits(d, s, px, weight, room);
  return all == s.size() ? s : s.substr(0, fits(d, s, px, weight, room - width(d, "...", px, weight))) + "...";
}
// Lines no wider than room, broken at spaces where there are any.
vector<string> wrap(const vise_draw_api_v1 *d, const string &text, float px, int32_t weight, float room, size_t most) {
  vector<string> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = min(text.find('\n', at), text.size());
    string rest = text.substr(at, end - at);
    at = end + 1;
    do {
      if (out.size() == most) { // more than there is room for
        out.back() = shorten(d, out.back() + " " + rest + " ...", px, weight, room);
        return out;
      }
      size_t n = fits(d, rest, px, weight, room), next = n;
      if (n < rest.size())
        if (const size_t space = rest.rfind(' ', n); space != string::npos && space > 0)
          n = space, next = space + 1;
      out.push_back(rest.substr(0, n));
      rest.erase(0, next);
    } while (!rest.empty());
  }
  return out;
}
void arrange(const vise_draw_api_v1 *d, Toast &t, float u) {
  t.u = u, t.w = t.h = 0, t.lines.clear();
  struct {
    const string &text;
    float size;
    int32_t weight;
    float bright;
    size_t most;
  } parts[] = {{t.mod, 20, VISE_TEXT_WEIGHT_SEMIBOLD, .97f, 1},
               {t.title, 18, VISE_TEXT_WEIGHT_REGULAR, .97f, 2},
               {t.text, 16, VISE_TEXT_WEIGHT_REGULAR, .72f, 6}};
  for (auto &p : parts)
    for (auto &line : wrap(d, p.text, p.size * u, p.weight, Width * u, p.most)) {
      t.w = max(t.w, width(d, line, p.size * u, p.weight)), t.h += p.size * 1.4f * u;
      t.lines.push_back({line, p.size, p.weight, p.bright});
    }
}
void draw(const vise_draw_api_v1 *d) {
  static uint64_t last = 0;
  static deque<Slot> slots;
  static int turn = 0;
  const uint64_t t = GetTickCount64();
  const double passed = min(double(t - last) / 1000, .5);
  last = t;
  lock_guard<mutex> l(lock);
  auto *a = canvasapi::api();
  if (now.empty() || !a || !ticked || t - ticked >= 1000) // ticks come only while the game itself runs
    return;
  while (slots.size() < Slots)
    slots.emplace_back(int(slots.size()));
  const bool messages = a->option("Toasts", 0, 0), updates = a->option("Updates", 0, 0);
  for (auto it = now.begin(); it != now.end();) {
    if (it->left > 0 && (it->update ? updates : messages)) {
      ++it;
      continue;
    }
    if (it->slot >= 0)
      slots[it->slot].used = false;
    it = now.erase(it);
  }
  const float u = d->viewport_height / 1080, pad = 16 * u, edge = 24 * u;
  for (size_t i = 0; i < min(now.size(), AtOnce); ++i) {
    Toast &o = now[i];
    if (o.slot < 0) {
      while (slots[turn].used)
        turn = (turn + 1) % Slots;
      slots[o.slot = turn].used = true;
      turn = (turn + 1) % Slots;
    }
    if (o.u != u)
      arrange(d, o, u);
    const float w = o.w + 2 * pad, h = o.h + 2 * pad - 4 * u;
    const auto p = slots[o.slot].spot.place(d->viewport_width - edge - w, edge, w, h);
    const float alpha = p.alpha * float(min(1., o.left / .3));
    if (p.alpha > .5f)
      o.left -= passed;
    if (alpha <= 0)
      continue;
    d->draw_rect(d->ctx, p.x, p.y, w, h, .07f, .08f, .11f, .94f * alpha, 12 * u);
    float y = p.y + pad;
    for (auto &line : o.lines) {
      const float c = line.bright;
      d->draw_text_px(d->ctx, p.x + pad, y, view(line.text.c_str()), line.size * u, line.weight, c * .96f, c * .97f, c,
                      alpha, VISE_TEXT_ALIGN_LEFT);
      y += line.size * 1.4f * u;
    }
  }
}
// What an event brings from a script: a text in quotes, with some characters written as \n or \u00e4.
string plain(vise_str_view_t p) {
  string out;
  if (p.len < 2 || p.data[0] != '"')
    return out;
  const string s(p.data + 1, p.len - 2);
  auto hex = [&](size_t at) {
    return at + 4 <= s.size() ? uint32_t(strtoul(s.substr(at, 4).c_str(), nullptr, 16)) : 0;
  };
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '\\' || i + 1 == s.size()) {
      out += s[i];
      continue;
    }
    const char c = s[++i];
    if (c != 'u') {
      out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
      continue;
    }
    uint32_t code = hex(i + 1);
    i += 4;
    if (code >= 0xD800 && code < 0xDC00 && s.compare(i + 1, 2, "\\u") == 0)
      code = 0x10000 + ((code - 0xD800) << 10) + (hex(i + 3) - 0xDC00 & 0x3FF), i += 6;
    if (code < 0x80)
      out += char(code);
    else if (code < 0x800)
      out += char(0xC0 | code >> 6), out += char(0x80 | code & 63);
    else if (code < 0x10000)
      out += char(0xE0 | code >> 12), out += char(0x80 | code >> 6 & 63), out += char(0x80 | code & 63);
    else
      out += char(0xF0 | code >> 18), out += char(0x80 | code >> 12 & 63), out += char(0x80 | code >> 6 & 63),
          out += char(0x80 | code & 63);
  }
  return out;
}
// From scripts: "<length of name>|<length of title>|<seconds>|<name><title><text>", so that any text can be sent.
void VISE_CALL onEvent(void *, vise_str_view_t, vise_str_view_t p) {
  const string s = plain(p);
  size_t name = 0, title = 0;
  float seconds = 0;
  int from = 0;
  if (sscanf(s.c_str(), "%zu|%zu|%f|%n", &name, &title, &seconds, &from) != 3 || !from || name > 200 || title > 500 ||
      from + name + title > s.size())
    return;
  add(s.substr(from, name).c_str(), s.substr(from + name, title).c_str(), s.substr(from + name + title).c_str(),
      seconds);
}
} // namespace toasts
