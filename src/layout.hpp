// Decides where everything goes. No Windows, no VISE in here.
// All lengths are overlay pixels, all times seconds.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace ss {
struct Rect {
  float x = 0, y = 0, w = 0, h = 0;
  float r() const { return x + w; }
  float b() const { return y + h; }
  bool hits(const Rect &o, float gap = 0) const {
    return x < o.r() + gap && r() + gap > o.x && y < o.b() + gap && b() + gap > o.y;
  }
  bool inside(const Rect &o, float slack = 0) const {
    return x >= o.x - slack && y >= o.y - slack && r() <= o.r() + slack && b() <= o.b() + slack;
  }
  bool close(const Rect &o, float d) const {
    return std::fabs(x - o.x) <= d && std::fabs(y - o.y) <= d && std::fabs(w - o.w) <= d && std::fabs(h - o.h) <= d;
  }
  bool ok() const {
    return std::isfinite(x + y + w + h) && w > 0 && h > 0 && std::fabs(x) < 1e5f && std::fabs(y) < 1e5f && w < 1e5f &&
           h < 1e5f;
  }
};
// Something to keep clear of. With an id it is known again after it moved.
struct Obstacle {
  Rect r;
  uint64_t id = 0;
};
enum Corner { Auto = -1, TopLeft, Top, TopRight, BottomLeft, Bottom, BottomRight, Corners };
enum Manage { Arrange, LeaveAlone, Hide, ByHand }; // ByHand: where the player moved it
enum Mode { WhenOverlapping, AlwaysLineUp };
enum Source { Plugin, Script, Captured };

struct Element {
  std::string key, label;
  std::string file; // of the mod that asks, in lower case
  Source source = Plugin;
  bool toast = false;
  bool ignored = false; // stays where the mod wants it, and nothing keeps clear of it
  int priority = 0;
  float maxW = 0, maxH = 0;
  // The player's choices, remembered.
  int rank = -1, corner = Auto, manage = Arrange;
  float putX = 0, putY = 0; // when ByHand: how far from where the mod draws it, at 1080 lines
  Rect home;                // and of a recognised one, the part of the screen that moves, at 1080 lines
  // What the mod asks for.
  Rect want;                    // as last asked
  Rect held;                    // as reserved: steadier than want
  float backW = -1, backH = -1; // how much larger its own background is than what it asks for, if known
  Rect less;                    // a smaller size waiting to be believed
  double smallSince = -1, seen = -1, goneSince = -1, appeared = 0;
  bool on = false;
  // What it gets.
  float dx = 0, dy = 0; // target, added to whatever the mod asks for
  bool shown = true;
  float fromX = 0, fromY = 0, fromA = 1;
  double movedAt = -9;
  bool fresh = true;    // no slide on the first answer
  uint32_t version = 0; // grows with every new target
  // Kept further from home than needed, see stay(): until when, and how far from home it could be.
  double settleAt = -1;
  float settleBy = 0;
};
struct Spot {
  float dx, dy, alpha;
};

constexpr float Off = -20000; // an element with no room is drawn here, out of sight
constexpr double SlideTime = .2, ShrinkWait = .5, GoneWait = .5, ClearWait = .5, SettleWait = 1;
constexpr float NearEnough = 150; // at 1080 lines: how much too far something may stay for that long

class Layout {
public:
  float W = 0, H = 0;
  Mode mode = WhenOverlapping;
  bool persistentFirst = true;               // who is closest to the edge: elements that stay, or messages
  float gap = 8, margin = 24;                // at 1080 lines
  std::vector<std::unique_ptr<Element>> all; // in the order they were first seen
  uint32_t runs = 0;
  bool dirty = true;

  Element *find(const std::string &key) const {
    for (auto &e : all)
      if (e->key == key)
        return e.get();
    return nullptr;
  }
  Element &get(const std::string &key) {
    if (auto e = find(key))
      return *e;
    all.push_back(std::make_unique<Element>());
    all.back()->key = all.back()->label = key;
    return *all.back();
  }
  void screen(float w, float h) {
    if (w > 0 && h > 0 && (w != W || h != H))
      W = w, H = h, dirty = true;
  }
  float unit() const { return H > 0 ? H / 1080 : 1; }

  // A mod shows its element here now. Cheap when nothing changed.
  void ask(Element &e, const Rect &r, double now) {
    e.seen = now;
    e.goneSince = -1;
    if (e.on && r.x == e.want.x && r.y == e.want.y && r.w == e.want.w && r.h == e.want.h)
      return;
    if (!r.ok())
      return;
    e.want = r;
    const Rect n = reserve(e, r);
    if (!e.on) {
      e.on = e.fresh = true;
      e.appeared = now;
      take(e, n);
      return;
    }
    if (!n.inside(e.held, 2)) { // grew or moved: at once
      take(e, n);
    } else if (n.w > e.held.w - 2 && n.h > e.held.h - 2) {
      e.smallSince = -1; // back to the full size
    } else if (e.smallSince < 0 || !n.close(e.less, 2)) {
      e.less = n;
      e.smallSince = now;
    }
  }
  void hide(Element &e, double now) {
    if (e.on && e.goneSince < 0)
      e.goneSince = now;
  }
  // Things that only the passing of time changes.
  void pass(double now) {
    for (auto &p : all) {
      auto &e = *p;
      if (!e.on)
        continue;
      if (e.goneSince >= 0 && now - e.goneSince >= GoneWait) {
        e.on = false;
        e.smallSince = -1;
        dirty = true;
      } else if (e.smallSince >= 0 && now - e.smallSince >= ShrinkWait) {
        take(e, e.less);
      }
      if (e.settleAt >= 0 && now >= e.settleAt)
        dirty = true;
    }
    auto live = std::remove_if(blocks.begin(), blocks.end(), [&](auto &b) { return now - b.seen >= ClearWait; });
    if (live != blocks.end()) {
      blocks.erase(live, blocks.end());
      dirty = gone = true;
    }
  }
  // What the game itself shows, and open menus of mods. Going away counts only after a moment.
  void obstacles(const std::vector<Obstacle> &now_, double now) {
    for (auto &o : now_) {
      auto old = std::find_if(blocks.begin(), blocks.end(), [&](auto &b) { return o.id && b.id == o.id; });
      if (old == blocks.end())
        old = std::find_if(blocks.begin(), blocks.end(), [&](auto &b) { return b.r.close(o.r, 3); });
      if (old == blocks.end()) {
        blocks.push_back({o.r, now, o.id}), dirty = true;
        continue;
      }
      old->seen = now, old->id = o.id;
      if (!old->r.close(o.r, 1)) // it moved: where it was is free at once
        old->r = o.r, dirty = true;
    }
  }
  void obstacles(const std::vector<Rect> &now_, double now) {
    std::vector<Obstacle> all;
    for (auto &r : now_)
      all.push_back({r});
    obstacles(all, now);
  }
  size_t obstacleCount() const { return blocks.size(); }
  const Rect &obstacle(size_t i) const { return blocks[i].r; }
  const Rect *obstacleOver(const Rect &r) const {
    for (auto &b : blocks)
      if (b.r.hits(r))
        return &b.r;
    return nullptr;
  }

  // Where an element is right now, on its way or there.
  static Spot at(const Element &e, double now) {
    double t = std::clamp((now - e.movedAt) / SlideTime, 0., 1.);
    float k = float(1 - (1 - t) * (1 - t) * (1 - t));
    float a = e.fromA + ((e.shown ? 1.f : 0.f) - e.fromA) * k;
    if (!e.shown && t >= 1)
      return {Off, Off, 0};
    return {e.fromX + (e.dx - e.fromX) * k, e.fromY + (e.dy - e.fromY) * k, a};
  }

  // Everything the player can put in order, first is closest to its corner.
  std::vector<Element *> ordered() const {
    std::vector<Element *> v;
    for (auto &e : all)
      v.push_back(e.get());
    std::stable_sort(v.begin(), v.end(), [&](auto *a, auto *b) { return before(a, b); });
    return v;
  }
  void move(Element &e, int by) { // up or down the list, among its own kind
    auto v = ordered();
    int i = int(std::find(v.begin(), v.end(), &e) - v.begin()), j = i + by;
    if (j < 0 || j >= int(v.size()) || v[j]->toast != e.toast)
      return;
    std::swap(v[i], v[j]);
    for (int n = 0; n < int(v.size()); n++)
      v[n]->rank = n;
    dirty = true;
  }

  static int cornerOf(const Rect &r, float W, float H) {
    float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    int side = cx < W * .4f ? 0 : cx > W * .6f ? 2 : 1;
    return side + (cy < H / 2 ? 0 : 3);
  }

  void run(double now) {
    if (!dirty || W <= 0)
      return;
    dirty = false;
    runs++;
    std::vector<Rect> taken;
    std::vector<Placed> ahead;
    for (auto &b : blocks)
      taken.push_back(b.r);
    const size_t notices = taken.size();
    auto v = ordered();
    for (auto e : v) // never moved, but everybody else keeps clear of them
      if (e->on && e->manage == LeaveAlone && !e->ignored) {
        taken.push_back(e->held);
        give(*e, 0, 0, true, now);
      } else if (e->on && e->manage == ByHand && !e->ignored) { // at once: it follows the player's keys
        const float dx = e->putX * unit(), dy = e->putY * unit();
        taken.push_back({e->held.x + dx, e->held.y + dy, e->held.w, e->held.h});
        if (e->fresh || !e->shown || dx != e->dx || dy != e->dy)
          e->version++;
        e->dx = e->fromX = dx, e->dy = e->fromY = dy, e->fromA = 1;
        e->movedAt = now - 1, e->fresh = false, e->shown = true;
      }
    for (auto e : v) {
      const double settleAt = e->settleAt;
      e->settleAt = -1;
      if (!e->on || ((e->manage == LeaveAlone || e->manage == ByHand) && !e->ignored))
        continue;
      if (e->ignored) {
        give(*e, 0, 0, true, now);
        continue;
      }
      if (e->manage == Hide) {
        give(*e, 0, 0, false, now);
        continue;
      }
      int c = e->corner == Auto ? cornerOf(e->held, W, H) : e->corner;
      Rect home = e->held;
      if (mode == AlwaysLineUp)
        home = atCorner(home, c, margin * unit(), margin * unit());
      else if (e->corner != Auto && e->corner != cornerOf(e->held, W, H)) {
        // The same distance from its new corner as the mod chose for the old one.
        float mx = std::max(0.f, std::min(home.x, W - home.r())), my = std::max(0.f, std::min(home.y, H - home.b()));
        home = atCorner(home, c, std::min(mx, W * .1f), std::min(my, H * .1f));
      }
      Rect spot;
      bool fits = place(home, c, e->toast, taken, ahead, spot);
      if (!fits && !e->toast) // out of order is better than out of sight; messages wait
        fits = place(home, c, e->toast, taken, {}, spot);
      if (fits && notices && !e->fresh && e->shown)
        stay(*e, home, c, taken, notices, settleAt, now, spot);
      if (fits) {
        taken.push_back(spot);
        ahead.push_back({home, spot, c, e->toast});
      }
      give(*e, fits ? spot.x - e->held.x : e->dx, fits ? spot.y - e->held.y : e->dy, fits, now);
    }
    gone = false;
  }

private:
  struct Block {
    Rect r;
    double seen;
    uint64_t id;
  };
  struct Placed {
    Rect home, spot;
    int corner;
    bool toast;
  };
  std::vector<Block> blocks;
  bool gone = false; // one of them went since the last layout

  bool before(const Element *a, const Element *b) const {
    if (a->toast != b->toast)
      return persistentFirst ? b->toast : a->toast;
    if (a->toast)
      return a->appeared < b->appeared;
    bool ra = a->rank >= 0, rb = b->rank >= 0;
    if (ra != rb)
      return ra;
    if (ra && a->rank != b->rank)
      return a->rank < b->rank;
    return !ra && a->priority > b->priority;
  }
  Rect atCorner(Rect r, int c, float mx, float my) const {
    r.x = c % 3 == 0 ? mx : c % 3 == 2 ? W - mx - r.w : (W - r.w) / 2;
    r.y = c < 3 ? my : H - my - r.h;
    return r;
  }
  Rect reserve(const Element &e, Rect r) const {
    int c = cornerOf(r, W, H);
    if (e.maxW > r.w) {
      r.x -= (e.maxW - r.w) * (c % 3) / 2;
      r.w = e.maxW;
    }
    if (e.maxH > r.h) {
      if (c >= 3)
        r.y -= e.maxH - r.h;
      r.h = e.maxH;
    }
    return r;
  }
  void take(Element &e, const Rect &r) {
    e.held = r;
    e.smallSince = -1;
    dirty = true;
  }
  void give(Element &e, float dx, float dy, bool shown, double now) {
    if (!e.fresh && shown == e.shown && std::fabs(dx - e.dx) < .5f && std::fabs(dy - e.dy) < .5f)
      return;
    auto s = at(e, now);
    e.dx = dx, e.dy = dy;
    if (e.fresh || s.alpha <= 0) // not on the screen: nothing to slide from
      e.fromX = dx, e.fromY = dy, e.fromA = e.fresh && shown ? 1.f : 0.f;
    else
      e.fromX = s.dx, e.fromY = s.dy, e.fromA = s.alpha;
    e.movedAt = e.fresh ? now - 1 : now;
    e.fresh = false;
    e.shown = shown;
    e.version++;
  }
  // Pushed away by several notices, one of which goes: stay for a moment instead of moving with every
  // change. Not when one only moved, not when that is far too far, and not for good: one notice may stay for minutes,
  // as a call does.
  void stay(Element &e, const Rect &home, int c, const std::vector<Rect> &taken, size_t notices, double settleAt,
            double now, Rect &spot) const {
    const Rect old{e.held.x + e.dx, e.held.y + e.dy, e.held.w, e.held.h};
    const float was = old.y - home.y, is = spot.y - home.y;
    if (std::fabs(old.x - spot.x) > .5f || was * is <= 0 || std::fabs(was) <= std::fabs(is) + .5f || old.y < -.5f ||
        old.b() > H + .5f || std::fabs(was - is) > NearEnough * unit())
      return;
    if (settleAt < 0 && !gone)
      return;
    if (settleAt < 0 || std::fabs(is - e.settleBy) > 1) // the wait starts, or starts again
      settleAt = now + SettleWait;
    if (now >= settleAt)
      return;
    bool blocked = false;
    for (size_t i = 0; i < taken.size(); i++) {
      if (old.hits(taken[i], gap * unit() - .5f))
        return;
      blocked |= i < notices && home.hits(taken[i], -1);
    }
    if (blocked)
      spot = old, e.settleAt = settleAt, e.settleBy = is;
  }
  // The home if it is free. Otherwise the nearest free place above or below, and only
  // when that column is full, the nearest column further in.
  bool place(const Rect &home, int c, bool toast, const std::vector<Rect> &taken, const std::vector<Placed> &ahead,
             Rect &out) const {
    const float g = gap * unit();
    const bool top = c < 3;
    // Those earlier in the order that want the same place, with no room in front of them.
    // When a notice pushes them away, this one must not slip into the space they left.
    std::vector<Rect> first;
    for (auto &p : ahead) {
      const float edge = top ? p.home.y : H - p.home.b(), mine = top ? home.y : H - home.b();
      const bool inFront = (p.corner < 3) == top && home.hits(p.home, g) && (edge <= mine + 2 || edge < home.h + g);
      // Messages and the elements that stay never mix in a corner, also when they would not overlap.
      const bool otherKind = p.toast != toast && p.corner == c && edge < H * .3f;
      if (inFront || otherKind)
        first.push_back(p.spot);
    }
    auto clear = [&](const Rect &r, float gap) {
      for (auto &t : taken)
        if (r.hits(t, gap))
          return false;
      for (auto &p : first)
        if (r.x < p.r() && r.r() > p.x && (top ? r.y < p.y : r.y > p.y))
          return false;
      return true;
    };
    out = home;
    if (clear(home, -1))
      return true;
    const Rect middle{W * .35f, H * .3f, W * .3f, H * .4f}; // kept free of things that move
    const bool central = home.hits(middle);
    auto column = [&](float x) {
      Rect r = home, best;
      r.x = x;
      float cost = 1e9f;
      auto attempt = [&](float y) {
        r.y = y;
        // On a tie, away from the edge.
        float way = std::fabs(y - home.y) + ((c < 3) == (y < home.y) ? .5f : 0);
        if (way < cost && y >= -.5f && r.b() <= H + .5f && (central || !r.hits(middle)) && clear(r, g - .5f))
          cost = way, best = r;
      };
      attempt(home.y);
      for (auto &t : taken)
        if (x < t.r() + g && x + r.w + g > t.x) {
          attempt(t.b() + g);
          attempt(t.y - g - r.h);
        }
      if (cost < 1e9f)
        out = best;
      return cost < 1e9f;
    };
    if (column(home.x))
      return true;
    std::vector<float> xs;
    for (auto &t : taken) {
      if (c % 3 != 2)
        xs.push_back(t.r() + g);
      if (c % 3 != 0)
        xs.push_back(t.x - g - home.w);
    }
    xs.erase(std::remove_if(xs.begin(), xs.end(),
                            [&](float x) {
                              return x < 0 || x + home.w > W || std::fabs(x - home.x) > W * .45f ||
                                     (c % 3 == 0 && x < home.x) || (c % 3 == 2 && x > home.x);
                            }),
             xs.end());
    std::sort(xs.begin(), xs.end(), [&](float a, float b) { return std::fabs(a - home.x) < std::fabs(b - home.x); });
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    for (float x : xs)
      if (column(x))
        return true;
    return false;
  }
};
} // namespace ss
