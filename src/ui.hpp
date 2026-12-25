// What the game's own interface has on the screen, and where (build 1.0.2.1).
// Read-only. The interface is a set of scenes, each with a flat list of elements;
// an element has a parent, a visible mark, a position and a size. The code that uses
// these is compared first, so on another build nothing here runs.
// Positions are an element's top left corner in units of its scene's root, 3840 x 2160
// for what is on the screen (seen in the game). Things drawn onto something else, such
// as the phone's own screen, have a differently shaped root.
namespace ui {
struct Check {
  uint32_t at;
  const char *hex;
};
const Check CODE[] = {
    {0x22D33E0, "488b05091ab507c3"},             // the interface object
    {0x5842104, "4c8db730080a00488d87f8970800"}, // where that pointer sits in it
    {0x5841EB1, "4c8db718cd0800"},               // and where the scenes sit
    {0x526ADE0, "8b6b1c"},                       // how many scenes
    {0x526ADFA, "488b4320"},                     // their list
    {0x530D60A, "488b9ef8120000"},               // elements: marks
    {0x530D61D, "488b86e8120000488b0cf8"},       // elements: list
    {0x530EC90, "80b955010000"
                "00488d91b0000000"}, // visible, size
};
const uint32_t OBJECT = 0x9E24DF0, TEXT_A = 0x61A2C90, TEXT_B = 0x61A38E0;
const int64_t SCENES = 0x8CD18 - 0x897F8;
// Where things are in the game's structures.
namespace at {
enum Manager { SceneCount = 0x1C, SceneList = 0x20 };
enum SceneField { Used = 0x12E4, Elements = 0x12E8, Marks = 0x12F8 };
enum Element {
  Kind = 0x00,
  Parent = 0x70,
  Width = 0x118,
  Height = 0x11C,
  Left = 0x120,
  Top = 0x124,
  Visible = 0x155,
  Opacity = 0x157
};
} // namespace at
const uint64_t KINDS_FROM = 0x5F41000, KINDS_TO = 0x67E2000; // the kinds are addresses in this part of the program
struct Item {
  uint64_t at, parent;
  uint32_t kind, scene;
  float x, y, w, h; // place and drawn size
  float rw, rh;     // the scene's root
};
const size_t MOST = 4096;
int ready = -1; // is this the known build: -1 not checked yet, 0 no, 1 yes
// Plain reads under SEH: the game may free an element while this looks at it.
template <class T> T get(uint64_t at) { return *(const volatile T *)at; }
bool matches(uint64_t base) {
  __try {
    for (const auto &c : CODE)
      for (int i = 0; c.hex[i * 2]; ++i) {
        auto digit = [](char h) { return h <= '9' ? h - '0' : h - 'a' + 10; };
        if (get<uint8_t>(base + c.at + i) != digit(c.hex[i * 2]) * 16 + digit(c.hex[i * 2 + 1]))
          return false;
      }
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
bool drawn(uint32_t kind);
struct Seen {
  uint32_t kind;
  uint64_t parent;
}; // what does not change while an element lives
bool learn(uint64_t base, uint64_t e, Seen &o) {
  __try {
    const uint64_t table = get<uint64_t>(e + at::Kind);
    o.kind = table < base + KINDS_FROM || table >= base + KINDS_TO ? 0 : uint32_t(table - base);
    o.parent = get<uint64_t>(e + at::Parent);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
bool visible(uint64_t e) {
  __try {
    return get<uint8_t>(e + at::Visible) == 1 && get<uint8_t>(e + at::Opacity);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
// One element whose parents are all showing. False if it is not showing itself.
bool look(uint64_t base, uint64_t e, uint64_t root, Item &o) {
  __try {
    if (get<uint8_t>(e + at::Visible) != 1 || !get<uint8_t>(e + at::Opacity))
      return false;
    const uint64_t table = get<uint64_t>(e + at::Kind);
    if (table < base + KINDS_FROM || table >= base + KINDS_TO)
      return false;
    o.at = e;
    o.kind = uint32_t(table - base);
    o.parent = get<uint64_t>(e + at::Parent);
    o.x = get<float>(e + at::Left), o.y = get<float>(e + at::Top);
    o.w = get<float>(e + at::Width), o.h = get<float>(e + at::Height);
    o.rw = get<float>(root + at::Width), o.rh = get<float>(root + at::Height);
    return isfinite(o.x + o.y + o.w + o.h + o.rw + o.rh) && o.w > 0 && o.h > 0;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
int scene(uint64_t scenes, uint32_t i, uint64_t &list, uint64_t &marks) {
  __try {
    if (i >= min(get<uint32_t>(scenes + at::SceneCount), 256u))
      return -1;
    uint64_t s = get<uint64_t>(get<uint64_t>(scenes + at::SceneList) + i * 8);
    if (!s)
      return 0;
    list = get<uint64_t>(s + at::Elements), marks = get<uint64_t>(s + at::Marks);
    return list && marks ? int(min(get<uint32_t>(s + at::Used), 20000u)) : 0;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return -1;
  }
}
// The scene's list as it is now, 0 for an unused place. What cannot be read counts as unused.
void copyList(uint64_t list, uint64_t marks, int count, uint64_t *out) {
  int i = 0;
  __try {
    for (; i < count; ++i)
      out[i] = get<uint8_t>(marks + i) & 4 ? 0 : get<uint64_t>(list + i * 8);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    for (; i < count; ++i)
      out[i] = 0;
  }
}
uint64_t object(uint64_t base) {
  __try {
    return get<uint64_t>(base + OBJECT);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return 0;
  }
}
// Asks the processor to fetch an element now, so that many arrive at once instead of one
// after the other. Harmless for an address that is no longer there.
void fetch(uint64_t e, bool all) {
  for (int part : {at::Kind, at::Parent})
    _mm_prefetch((const char *)(e + part), _MM_HINT_T0);
  if (all)
    for (int part : {at::Width, at::Visible})
      _mm_prefetch((const char *)(e + part), _MM_HINT_T0);
}
// Finds what is showing without touching all of it. The lists of elements are small and
// quick to compare; the elements are spread over the game's memory and slow to read. So it
// remembers which are of interest and what each sits in, and leaves out everything inside
// something hidden. What it remembers is read again: at once when a place in a list
// changes, on every look for the first second after that, and otherwise every tenth look.
struct Reader {
  static constexpr int None = -2, Top = -1; // nothing of interest; sits in nothing
  static constexpr uint32_t Again = 10, Young = 20;
  struct Node { // something that holds others
    uint64_t at, root = 0;
    int parent = None;
    uint32_t read = 0, seen = 0; // the look it was last learnt and judged in
    bool shows = false;
  };
  struct Scene {
    vector<uint64_t> at;
    vector<int> in; // None, Top or a node
    vector<uint8_t> young;
  };
  vector<Scene> scenes;
  vector<Node> nodes;
  unordered_map<uint64_t, int> index;
  vector<uint64_t> list;
  struct Place {
    uint32_t scene, i;
  };
  vector<Place> todo;
  vector<int> now; // where each node goes when others are dropped
  static constexpr size_t Ahead = 12;
  uint32_t turn = 0;
  size_t places = 0, reads = 0; // of the last look

  // The node for an element that holds others, learnt again if that was not done on this look.
  int node(uint64_t at, int depth = 0) {
    if (!at)
      return Top;
    if (depth > 63)
      return None;
    auto known = index.find(at);
    int i = known == index.end() ? int(nodes.size()) : known->second;
    if (known == index.end()) {
      index.emplace(at, i);
      nodes.push_back({at});
    }
    if (nodes[i].read != turn) {
      nodes[i].read = turn;
      ++reads;
      Seen s;
      const int up = learn(0, at, s) ? node(s.parent, depth + 1) : None;
      nodes[i].parent = up;
    }
    return i;
  }
  // Whether a node and everything it sits in are visible. Judged once a look.
  bool shows(int i) {
    if (i < 0)
      return i == Top;
    if (nodes[i].seen == turn)
      return nodes[i].shows;
    nodes[i].seen = turn;
    nodes[i].shows = false; // also ends a circle
    const int up = nodes[i].parent;
    if (!shows(up))
      return false;
    ++reads;
    nodes[i].root = up == Top ? nodes[i].at : nodes[up].root;
    return nodes[i].shows = visible(nodes[i].at);
  }
  // What the element at place i of a scene sits in, or None when it is of no interest.
  void read(uint64_t base, Scene &s, int i) {
    ++reads;
    Seen e;
    const int was = s.in[i];
    s.in[i] = None;
    if (!learn(base, s.at[i], e))
      return;
    if (drawn(e.kind)) // mostly it still sits where it did
      s.in[i] = was == Top && !e.parent || was >= 0 && nodes[was].at == e.parent ? was : node(e.parent);
    if (s.young[i] && index.count(s.at[i])) // it holds others itself
      node(s.at[i]);
  }
  // Drops the nodes nothing sits in any more. The game frees such elements, and reading freed memory
  // is slow: every try raises an exception. Kept, they made each look slower the longer the game ran.
  void forget() {
    now.assign(nodes.size(), None);
    size_t used = 0;
    for (const auto &s : scenes)
      for (int n : s.in)
        for (; n >= 0 && now[n] == None; n = nodes[n].parent)
          now[n] = Top, ++used;
    if (used == nodes.size())
      return;
    int kept = 0;
    for (size_t i = 0; i < nodes.size(); ++i)
      if (now[i] == None)
        index.erase(nodes[i].at);
      else
        index[nodes[i].at] = now[i] = kept, nodes[kept++] = nodes[i];
    nodes.resize(kept);
    for (auto &n : nodes)
      if (n.parent >= 0)
        n.parent = now[n.parent];
    for (auto &s : scenes)
      for (int &n : s.in)
        if (n >= 0)
          n = now[n];
  }
  // The element that decides the scale of what is at place i.
  uint64_t rootOf(const Scene &s, int i) const { return s.in[i] == Top ? s.at[i] : nodes[s.in[i]].root; }
  size_t showing(uint64_t base, vector<Item> &out) {
    out.clear();
    places = reads = 0;
    if (ready < 0)
      ready = matches(base);
    const uint64_t top = ready ? object(base) : 0;
    if (!top)
      return 0;
    ++turn;
    todo.clear();
    uint32_t count = 0;
    for (;; ++count) { // first learn what is new
      uint64_t from = 0, marks = 0;
      const int n = scene(top + SCENES, count, from, marks);
      if (n < 0)
        break;
      if (scenes.size() <= count)
        scenes.emplace_back();
      auto &s = scenes[count];
      s.at.resize(n), s.in.resize(n, None), s.young.resize(n), list.resize(n);
      copyList(from, marks, n, list.data());
      places += n;
      for (int i = 0; i < n; ++i) {
        if (list[i] != s.at[i]) {
          s.at[i] = list[i], s.in[i] = None, s.young[i] = list[i] ? Young : 0;
          if (list[i])
            todo.push_back({count, uint32_t(i)});
        } else if (list[i] && (s.young[i] || (i + turn) % Again == 0)) {
          s.young[i] -= s.young[i] > 0;
          todo.push_back({count, uint32_t(i)});
        }
      }
    }
    scenes.resize(count);
    forget();
    // What holds others is learnt again in turn too, and what was judged last time will be again.
    const size_t held = nodes.size();
    for (size_t i = 0; i < held; ++i) {
      if ((i + turn) % Again == 0)
        fetch(nodes[i].at, false);
      if (nodes[i].seen + 1 == turn)
        _mm_prefetch((const char *)(nodes[i].at + at::Visible), _MM_HINT_T0);
    }
    for (size_t i = (Again - turn % Again) % Again; i < held; i += Again)
      node(nodes[i].at);
    auto each = [&](bool all, auto &&f) {
      for (size_t n = 0; n < min(Ahead, todo.size()); ++n)
        fetch(scenes[todo[n].scene].at[todo[n].i], all);
      for (size_t n = 0; n < todo.size(); ++n) {
        if (n + Ahead < todo.size())
          fetch(scenes[todo[n + Ahead].scene].at[todo[n + Ahead].i], all);
        f(todo[n].scene, todo[n].i);
      }
    };
    each(false, [&](uint32_t c, uint32_t i) { read(base, scenes[c], i); });
    todo.clear(); // then read what can be showing
    for (uint32_t c = 0; c < count; ++c)
      for (size_t i = 0; i < scenes[c].at.size(); ++i)
        if (scenes[c].in[i] != None && shows(scenes[c].in[i]))
          todo.push_back({c, uint32_t(i)});
    each(true, [&](uint32_t c, uint32_t i) {
      auto &s = scenes[c];
      if (out.size() >= MOST)
        return;
      ++reads;
      Item item{};
      if (!look(base, s.at[i], rootOf(s, i), item) || !drawn(item.kind))
        return;
      if (item.parent != (s.in[i] == Top ? 0 : nodes[s.in[i]].at)) { // moved to another parent
        s.young[i] = Young;
        read(base, s, int(i));
        if (s.in[i] == None || !shows(s.in[i]) || !look(base, s.at[i], rootOf(s, i), item))
          return;
      }
      item.scene = c;
      out.push_back(item);
    });
    return out.size();
  }
};
// Text, pictures and boxes. The rest only hold others and can be there while empty.
bool drawn(uint32_t kind) {
  for (uint32_t k : {0x619D8F0u, 0x619DBA0u, 0x61A0F90u, TEXT_A, TEXT_B, 0x61A3E80u, 0x61A7660u, 0x630F060u})
    if (k == kind)
      return true;
  return false;
}
// What gets in the way of mods: things the game shows that were not there all along.
// Whatever stays for over a minute belongs there and no longer counts, until it goes.
struct Finder {
  Reader reader;
  vector<Item> items;
  map<uint64_t, double> since;
  void find(uint64_t base, float W, float H, double now, vector<ss::Obstacle> &out) {
    out.clear();
    reader.showing(base, items);
    map<uint64_t, double> still;
    for (const auto &i : items) {
      if (!drawn(i.kind) || i.rw < 1000 || i.rw < i.rh * 1.2 || i.w > i.rw * .6 && i.h > i.rh * .6)
        continue;
      auto old = since.find(i.at);
      double start = still[i.at] = old == since.end() ? now : old->second;
      if (now - start > 60)
        continue;
      const float x = W / i.rw, y = H / i.rh;
      ss::Rect r{i.x * x, i.y * y, i.w * x, i.h * y};
      if (r.hits({0, 0, W, H}))
        out.push_back({r, i.at});
    }
    since.swap(still);
    // Only the outermost: a notice counts once, not once per word.
    sort(out.begin(), out.end(), [](auto &a, auto &b) { return a.r.w * a.r.h > b.r.w * b.r.h; });
    size_t kept = 0;
    for (size_t i = 0; i < out.size() && kept < 64; ++i) {
      bool in = false;
      for (size_t k = 0; k < kept && !in; ++k)
        in = out[i].r.inside(out[k].r, 1);
      if (!in)
        out[kept++] = out[i];
    }
    out.resize(kept);
  }
};
} // namespace ui
