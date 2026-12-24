// The quick look at the game's interface against the full one it replaced, on an interface
// that changes at random. The same must show, in the same order and place.
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
#include "layout.hpp"
using namespace std;
#include "ui_reference.hpp"
#include "ui.hpp"
mt19937 rnd(7);
int upTo(int n) { return int(rnd() % n); }
template <class T> void put(uint64_t at, T v) { memcpy((void *)at, &v, sizeof v); }
struct World {
  uint64_t base, heap, spread, scenes, lists[3], marks[3], scene[3];
  static constexpr int Most = 1500, Pages = 60000;
  vector<uint64_t> freeAt, slot[3], boxes; // boxes hold others
  uint64_t fresh() {
    uint64_t a = freeAt.back();
    freeAt.pop_back();
    VirtualAlloc((void *)a, 4096, MEM_COMMIT, PAGE_READWRITE);
    return a;
  }
  World() {
    base = (uint64_t)VirtualAlloc(nullptr, 0xA000000, MEM_RESERVE, PAGE_READWRITE);
    VirtualAlloc((void *)((base + ui::OBJECT) & ~0xFFFull), 0x2000, MEM_COMMIT, PAGE_READWRITE);
    heap = (uint64_t)VirtualAlloc(nullptr, 0x200000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    spread = (uint64_t)VirtualAlloc(nullptr, uint64_t(Pages) * 4096, MEM_RESERVE, PAGE_READWRITE);
    for (int i = 0; i < Pages; i++)
      freeAt.push_back(spread + i * 4096ull + upTo(40) * 64);
    shuffle(freeAt.begin(), freeAt.end(), rnd);
    put(base + ui::OBJECT, heap);
    scenes = heap + ui::SCENES;
    put<uint32_t>(scenes + 0x1C, 3);
    put(scenes + 0x20, heap + 0x8000);
    for (int s = 0; s < 3; s++) {
      scene[s] = heap + 0x10000 + s * 0x2000, lists[s] = heap + 0x20000 + s * 0x8000,
      marks[s] = heap + 0x80000 + s * 0x4000;
      put(heap + 0x8000 + s * 8, scene[s]);
      put(scene[s] + 0x12E8, lists[s]);
      put(scene[s] + 0x12F8, marks[s]);
    }
    for (int i = 0; i < 3; i++)
      add(i, 0, 0, true); // roots
    for (int i = 0; i < 40; i++)
      add(i % 3, 0, boxes[i % 3], upTo(6) == 0);
    for (int i = 0; i < 1750; i++)
      grow();
  }
  void fill(uint64_t e, uint32_t kind, uint64_t parent, bool on) {
    put(e, base + (kind ? kind : 0x6310470u));
    put(e + 0x70, parent);
    put<uint8_t>(e + 0x155, on);
    put<uint8_t>(e + 0x157, 100);
    put<float>(e + 0x118, parent ? float(5 + upTo(500)) : 3840.f);
    put<float>(e + 0x11C, parent ? float(5 + upTo(300)) : 2160.f);
    put<float>(e + 0x120, float(upTo(3000)));
    put<float>(e + 0x124, float(upTo(2000)));
  }
  void set(int s, int i, uint64_t e) {
    put(lists[s] + i * 8, e ? e : 0xDEADull);
    put<uint8_t>(marks[s] + i, e ? 0 : 4);
  }
  uint64_t add(int s, uint32_t kind, uint64_t parent, bool on) {
    uint64_t e = fresh();
    fill(e, kind, parent, on);
    int i = int(find(slot[s].begin(), slot[s].end(), 0ull) - slot[s].begin());
    if (i == int(slot[s].size())) {
      if (i >= Most)
        return 0;
      slot[s].push_back(e);
    } else
      slot[s][i] = e;
    set(s, i, e);
    put<uint32_t>(scene[s] + 0x12E4, uint32_t(slot[s].size()));
    if (!kind)
      boxes.push_back(e);
    return e;
  }
  uint32_t kind() {
    static const uint32_t k[] = {0x619D8F0, 0x619DBA0, ui::TEXT_A, ui::TEXT_B, 0x61A7660};
    return k[upTo(5)];
  }
  void grow() {
    bool box = upTo(4) == 0;
    add(upTo(3), box ? 0 : kind(), boxes[3 + upTo(int(boxes.size()) - 3)], upTo(3) > 0);
  }
  uint64_t any(int &s, int &i) {
    do
      s = upTo(3), i = upTo(int(slot[s].size()));
    while (!slot[s][i]);
    return slot[s][i];
  }
  // Changes a look must see at once.
  vector<pair<uint64_t, uint64_t>> late; // made in steps: in the list first, its parent set a little later
  void change() {
    int s, i;
    uint64_t e = any(s, i);
    switch (upTo(9)) {
    case 0:
    case 1:
    case 2:
      put<uint8_t>(e + 0x155, upTo(2));
      break;
    case 3:
      put<uint8_t>(e + 0x157, upTo(3) * 50);
      break;
    case 4:
      put<float>(e + 0x120, float(upTo(3000)));
      put<float>(e + 0x118, float(upTo(400)));
      break;
    case 5:
      grow();
      break;
    case 6:
      if (find(boxes.begin(), boxes.begin() + 43, e) == boxes.begin() + 43) {
        slot[s][i] = 0, set(s, i, 0);
        boxes.erase(remove(boxes.begin(), boxes.end(), e), boxes.end());
      }
      break;
    case 7:
      put<uint8_t>(boxes[3 + upTo(40)] + 0x155, upTo(5) == 0);
      break; // a whole panel
    case 8:
      if (freeAt.size() > 100) {
        uint64_t n = add(s, kind(), 0, true);
        if (n)
          late.push_back({n, boxes[3 + upTo(40)]});
      }
      break;
    }
    if (late.size() > 3)
      put(late[0].first + 0x70, late[0].second), late.erase(late.begin());
  }
  // Changes that may be seen up to half a second later: the same address turned into something else between two looks.
  void sneak() {
    int s, i;
    uint64_t e = any(s, i);
    if (find(boxes.begin(), boxes.end(), e) != boxes.end()) {
      if (find(boxes.begin(), boxes.begin() + 43, e) == boxes.begin() + 43)
        put(e + 0x70, boxes[3 + upTo(40)]);
    } else
      fill(e, kind(), boxes[3 + upTo(int(boxes.size()) - 3)], true);
  }
};
bool same(const vector<old_ui::Item> &a, const vector<ui::Item> &b) {
  if (a.size() != b.size())
    return false;
  for (size_t i = 0; i < a.size(); i++)
    if (a[i].at != b[i].at || a[i].kind != b[i].kind || a[i].x != b[i].x || a[i].y != b[i].y || a[i].w != b[i].w ||
        a[i].h != b[i].h || a[i].rw != b[i].rw || a[i].rh != b[i].rh || a[i].scene != b[i].scene)
      return false;
  return true;
}
double secs() {
  LARGE_INTEGER f, t;
  QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t);
  return double(t.QuadPart) / f.QuadPart;
}
// A long session: panels open and close, and the game frees or reuses their memory. The price of a look must not grow.
bool longSession() {
  World w;
  ui::Reader r;
  vector<ui::Item> b;
  double first = 0, last = 0;
  for (int n = 0; n < 6000; n++) {
    int s = upTo(3);
    vector<pair<int, uint64_t>> made; // place in the list, element
    uint64_t panel = 0;
    for (int i = 0; i < 6; i++) { // a panel, a box in it, and what they show
      uint64_t e = w.add(s, i < 2 ? 0 : w.kind(), i == 0 ? w.boxes[s] : panel, true);
      if (i < 2)
        panel = e, w.boxes.pop_back();
      made.push_back({int(find(w.slot[s].begin(), w.slot[s].end(), e) - w.slot[s].begin()), e});
    }
    r.showing(w.base, b);
    for (auto &m : made) {
      w.slot[s][m.first] = 0, w.set(s, m.first, 0);
      if (n % 3) // most pages go back to Windows, others keep what was there
        VirtualFree((void *)(m.second & ~0xFFFull), 4096, MEM_DECOMMIT), w.freeAt.insert(w.freeAt.begin(), m.second);
    }
    const double t = secs();
    r.showing(w.base, b);
    const double took = secs() - t;
    if (n < 500)
      first += took;
    else if (n >= 5500)
      last += took;
  }
  printf("a long session: one look %.0f us at first, %.0f us in the end, %zu containers remembered\n", first / 500 * 1e6,
         last / 500 * 1e6, r.nodes.size());
  return last < first * 2 && r.nodes.size() < 2 * w.boxes.size();
}
int main() {
  old_ui::ready = ui::ready = 1;
  World w;
  ui::Reader r;
  vector<old_ui::Item> a;
  vector<ui::Item> b;
  size_t most = 0;
  auto look = [&] {
    old_ui::showing(w.base, a);
    r.showing(w.base, b);
    most = max(most, a.size());
    return same(a, b);
  };
  for (int n = 0; n < 20000; n++) {
    for (int k = upTo(4); k > 0; k--)
      w.change();
    if (!look()) {
      printf("FAILED: look %d differs, %zu showing, %zu found\n", n, a.size(), b.size());
      return 1;
    }
  }
  printf("20000 looks at a changing interface: always the same, up to %zu showing\n", most);
  int late = 0, worst = 0;
  for (int n = 0; n < 2000; n++) {
    for (int k = 0; k < 3; k++)
      w.sneak();
    int k = 0;
    while (!look() && k < 50)
      k++;
    late += k > 0, worst = max(worst, k);
  }
  printf("addresses reused unseen: %d of 2000 seen later, at most %d looks\n", late, worst);
  if (worst > 11) {
    puts("FAILED: too late");
    return 1;
  }
  // Time, with the processor's memory cache emptied in between, as the game does.
  vector<char> junk(96 << 20);
  double told = 0, tnew = 0;
  long sum = 0;
  size_t reads = 0;
  for (int n = 0; n < 300; n++) {
    for (size_t i = 0; i < junk.size(); i += 64)
      sum += junk[i]++;
    double t = secs();
    old_ui::showing(w.base, a);
    told += secs() - t;
    for (size_t i = 0; i < junk.size(); i += 64)
      sum += junk[i]++;
    t = secs();
    r.showing(w.base, b);
    tnew += secs() - t;
    reads += r.reads;
  }
  printf("one look at %zu elements, %zu showing: %.0f us before, %.0f us now, %zu reads%s\n", r.places, b.size(),
         told / 300 * 1e6, tnew / 300 * 1e6, reads / 300, sum == 1 ? " " : "");
  // Freed memory must not bring it down.
  for (int s = 0; s < 3; s++)
    for (size_t i = 0; i < w.slot[s].size(); i += 3)
      if (w.slot[s][i])
        VirtualFree((void *)(w.slot[s][i] & ~0xFFFull), 4096, MEM_DECOMMIT);
  for (int n = 0; n < 30; n++)
    look(); // the full look is no reference here: a freed parent made it take the next in it for showing
  if (b.size() > a.size()) {
    puts("FAILED: after memory was freed");
    return 1;
  }
  puts("freed memory is survived");
  if (!longSession()) {
    puts("FAILED: looks get slower the longer the game runs");
    return 1;
  }
  puts("interface: passed");
}
