#include "../src/layout.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace ss;
#define check(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) {                                                                                                        \
      printf("FAILED line %d: %s\n", __LINE__, #x);                                                                    \
      exit(1);                                                                                                         \
    }                                                                                                                  \
  } while (0)
struct Bench {
  Layout l;
  double t = 100;
  Bench() { l.screen(1920, 1080); }
  Element &put(const char *k, Rect r) {
    auto &e = l.get(k);
    l.ask(e, r, t);
    return e;
  }
  void run(double dt = 0) { // everything that is on keeps asking
    for (double end = t + dt;; t += .05) {
      l.pass(t);
      l.run(t);
      if (t >= end - 1e-9)
        break;
    }
  }
  Rect at(const char *k) {
    auto &e = *l.find(k);
    auto s = Layout::at(e, t);
    return {e.held.x + s.dx, e.held.y + s.dy, e.held.w, e.held.h};
  }
  bool visible(const char *k) {
    auto &e = *l.find(k);
    return e.on && Layout::at(e, t).alpha > 0;
  }
  void apart() {
    for (auto &a : l.all)
      for (auto &b : l.all)
        if (a < b && a->on && b->on && a->shown && b->shown && a->manage != LeaveAlone && b->manage != LeaveAlone) {
          Rect ra{a->held.x + a->dx, a->held.y + a->dy, a->held.w, a->held.h},
              rb{b->held.x + b->dx, b->held.y + b->dy, b->held.w, b->held.h};
          check(!ra.hits(rb, -1.5f));
        }
  }
};
int main() {
  { // two persistent ones, both top right: the second goes below the first
    Bench b;
    b.put("a", {1600, 20, 300, 100});
    b.put("b", {1700, 20, 200, 60});
    b.run();
    check(b.at("a").y == 20 && b.at("b").y == 128 && b.at("b").x == 1700);
    // the first one shrinks: nothing for a moment, then the second follows, sliding
    b.put("a", {1600, 20, 300, 60});
    b.run(.3);
    check(b.at("b").y == 128);
    b.run(.25);
    check(b.at("b").y <= 128 && b.at("b").y > 88);
    b.run(.3);
    check(b.at("b").y == 88);
    // grows: at once
    b.put("a", {1600, 20, 300, 200});
    b.run(.25);
    check(b.at("b").y == 228);
    // tiny changes do nothing
    auto runs = b.l.runs;
    b.put("a", {1600, 20, 301, 199});
    b.run(1);
    check(b.l.runs == runs);
    // goes away: the gap closes after half a second
    b.l.hide(*b.l.find("a"), b.t);
    b.run(.4);
    check(b.at("b").y == 228);
    b.run(.5);
    check(b.at("b").y == 20);
    // and comes back to its place
    b.put("a", {1600, 20, 300, 200});
    b.run(.3);
    check(b.at("a").y == 20 && b.at("b").y == 228);
  }
  { // a size that keeps changing keeps the largest
    Bench b;
    b.put("a", {1600, 20, 300, 100});
    b.put("b", {1600, 20, 300, 60});
    b.run();
    for (int i = 0; i < 40; i++) {
      b.put("a", {1600, 20, 300, i % 2 ? 100.f : 80.f});
      b.run(.1);
      check(b.at("b").y == 128);
    }
  }
  { // room reserved up front
    Bench b;
    auto &a = b.l.get("a");
    a.maxH = 200;
    b.put("a", {1600, 20, 300, 50});
    b.put("b", {1600, 20, 300, 60});
    b.run();
    check(b.at("b").y == 228);
    auto runs = b.l.runs;
    b.put("a", {1600, 20, 300, 180});
    b.run(1);
    check(b.l.runs == runs);
  }
  { // bottom corner stacks upwards; nothing overlaps, nothing moves
    Bench b;
    b.put("a", {1600, 900, 300, 150});
    b.put("b", {1600, 950, 300, 100});
    b.put("c", {20, 20, 100, 100});
    b.run();
    check(b.at("b").y == 792 && b.at("c").x == 20 && b.at("c").y == 20);
    // the game's pop-up in that corner moves both away and back
    for (int i = 0; i < 10; i++) {
      b.l.obstacles({{1550, 980, 350, 80}}, b.t);
      b.run(.05);
    }
    check(b.at("a").b() == 972 && b.at("b").b() == 814);
    b.apart();
    b.run(.3);
    check(b.at("a").b() == 972);
    b.run(.6);
    check(b.at("a").y == 900 && b.at("b").y == 792);
  }
  { // messages: after the permanent ones, oldest closest, and they close up
    Bench b;
    auto msg = [&](const char *k) {
      auto &e = b.l.get(k);
      e.toast = true;
      b.put(k, {1600, 20, 300, 50});
      b.run(.1);
    };
    msg("m1");
    msg("m2");
    b.put("hud", {1600, 20, 300, 100});
    msg("m3");
    b.run(.3);
    check(b.at("hud").y == 20 && b.at("m1").y == 128 && b.at("m2").y == 186 && b.at("m3").y == 244);
    b.l.hide(*b.l.find("m1"), b.t);
    b.run(1);
    check(b.at("m2").y == 128 && b.at("m3").y == 186);
  }
  { // a notice of the game leaves room for messages but not for the panel: the order stays
    Bench b;
    b.l.screen(2560, 1440);
    auto show = [&](double s) {
      for (int i = 0; i < s * 20; i++) {
        b.l.obstacles({{2100, 100, 440, 90}}, b.t);
        b.run(.05);
      }
    };
    b.put("panel", {2276, 24, 260, 108});
    for (auto k : {"m1", "m2", "m3"}) {
      b.l.get(k).toast = true;
      b.put(k, {2296, 24, 240, 36});
    }
    b.run(.3);
    check(b.at("panel").y == 24 && b.at("m1").y > 132);
    show(1);
    check(b.at("panel").y > 190 && b.at("m1").y > b.at("panel").b() && b.at("m2").y > b.at("m1").b());
    b.apart();
    b.run(1);
    check(b.at("panel").y == 24 && b.at("m1").y > 132);
  }
  { // button prompts of the phone, as logged in the game: up once, not up and down with each
    Bench b;
    b.l.screen(2560, 1440);
    auto &e = b.put("gauge", {2053, 1218, 460, 199});
    b.run();
    auto show = [&](std::vector<Rect> r, double s) {
      for (int i = 0; i < s * 20; i++) {
        b.l.obstacles(r, b.t);
        b.run(.05);
      }
    };
    const Rect low{2461, 1355, 55, 55}, mid{2361, 1279, 98, 69}, high{2304, 1209, 155, 69};
    show({low, mid, high}, 1);
    check(e.dy < -210);
    auto v = e.version;
    show({low, mid}, 2);
    show({low}, 2);
    show({low, mid, high}, 2);
    check(e.version == v && b.at("gauge").b() < high.y);
    b.run(1);
    check(e.dy == 0);
  }
  { // a call: the phone shows more above its card for a moment, then only the card stays
    Bench b;
    b.l.screen(2560, 1440);
    auto &e = b.put("gauge", {2053, 1218, 460, 199});
    b.run();
    auto show = [&](std::vector<Rect> r, double s) {
      for (int i = 0; i < s * 20; i++) {
        b.l.obstacles(r, b.t);
        b.run(.05);
      }
    };
    const Rect card{1989, 1296, 523, 107}, above{2076, 1150, 384, 69}, high{2076, 765, 384, 300};
    auto overCard = [&] { return b.at("gauge").b() < card.y && b.at("gauge").b() > card.y - 12; };
    show({card}, 1);
    check(overCard());
    show({card, above, high}, 1);
    check(b.at("gauge").b() < high.y);
    show({card}, 1); // far away: back as soon as the rest is gone
    check(overCard());
    show({card, above}, 1);
    check(b.at("gauge").b() < above.y);
    show({card}, 2); // a little too high: only once it stays that way
    check(b.at("gauge").b() < above.y);
    show({card}, 2);
    check(overCard());
    const auto v = e.version;
    show({card}, 20); // and then it rests
    check(e.version == v);
    b.run(1);
    check(e.dy == 0);
  }
  { // the same in the bottom corner, and for a message that wants to be a little closer to the edge
    Bench b;
    b.put("panel", {1600, 956, 300, 100});
    b.l.get("m").toast = true;
    b.put("m", {1600, 1020, 300, 40});
    for (int i = 0; i < 20; i++) {
      b.l.obstacles({{1550, 940, 350, 60}}, b.t);
      b.run(.05);
    }
    check(b.at("panel").b() < 940 && b.at("m").b() < b.at("panel").y);
  }
  { // what wants to be in front of its own kind, and has the room, stays there; a message does not
    Bench b;
    b.put("panel", {1600, 200, 300, 100});
    b.put("small", {1600, 20, 300, 40});
    b.l.get("m").toast = true;
    b.put("m", {1600, 80, 300, 40});
    b.run(.3);
    check(b.at("small").y == 20 && b.at("panel").y == 200 && b.at("m").y == 308);
  }
  { // anything in one corner, any notices: the order holds within a column
    std::mt19937 g(9);
    auto f = [&](float a, float z) { return std::uniform_real_distribution<float>(a, z)(g); };
    for (int round = 0; round < 2000; round++) {
      Bench b;
      char k[8];
      b.l.obstacles({{f(1400, 1700), f(0, 700), 300, f(20, 200)}}, b.t);
      bool low = round % 2;
      for (int i = 0; i < 6; i++) {
        snprintf(k, 8, "%d", i);
        float h = f(20, 90);
        b.l.get(k).toast = i > 2;
        b.put(k, {1600, low ? 1056 - h : 24, 280, h});
      }
      b.run();
      b.apart();
      for (int i = 1; i < 6; i++) {
        auto &p = *b.l.all[i - 1], &e = *b.l.all[i];
        if (p.dx == e.dx)
          check(low ? e.held.b() + e.dy < p.held.y + p.dy : e.held.y + e.dy > p.held.b() + p.dy);
      }
    }
  }
  { // full: a second column, then hidden, and back when there is room
    Bench b;
    char k[8];
    for (int i = 0; i < 6; i++) {
      snprintf(k, 8, "e%d", i);
      b.put(k, {1600, 20, 300, 300});
    }
    b.run();
    b.apart();
    check(b.at("e0").x == 1600 && b.at("e2").x == 1600 && b.at("e3").x < 1300 && b.visible("e3"));
    for (int i = 6; i < 20; i++) {
      snprintf(k, 8, "e%d", i);
      b.put(k, {1600, 20, 300, 300});
    }
    b.run(.3);
    b.apart();
    check(!b.visible("e19") && b.visible("e0"));
    check(Layout::at(*b.l.find("e19"), b.t).dx < -10000);
    for (int i = 0; i < 19; i++) {
      snprintf(k, 8, "e%d", i);
      b.l.hide(*b.l.find(k), b.t);
    }
    b.run(1);
    check(b.visible("e19") && b.at("e19").y == 20 && b.at("e19").x == 1600);
  }
  { // the player's order, corner and on/off; order survives by rank
    Bench b;
    auto &a = b.put("a", {1600, 20, 300, 100});
    auto &c = b.put("b", {1600, 20, 300, 60});
    b.run();
    b.l.move(c, -1);
    b.run(.3);
    check(b.at("b").y == 20 && b.at("a").y == 88);
    b.l.move(c, -1);
    check(b.l.ordered()[0] == &c); // already first
    c.corner = BottomLeft;
    b.l.dirty = true;
    b.run(.3);
    check(b.at("b").x == 20 && b.at("b").b() == 1060 && b.at("a").y == 20);
    c.manage = Hide;
    b.l.dirty = true;
    b.run(.3);
    check(!b.visible("b"));
    c.corner = Auto;
    c.manage = LeaveAlone;
    b.l.dirty = true;
    b.run(.3);
    check(b.at("b").y == 20 && b.at("a").y == 88);
    (void)a;
  }
  { // priority decides until the player does
    Bench b;
    b.put("a", {1600, 20, 300, 100});
    b.l.get("b").priority = 5;
    b.put("b", {1600, 20, 300, 60});
    b.run();
    check(b.at("b").y == 20 && b.at("a").y == 88);
  }
  { // always line up
    Bench b;
    b.put("a", {1500, 200, 300, 100});
    b.put("b", {1700, 400, 100, 60});
    b.l.mode = AlwaysLineUp;
    b.run();
    check(b.at("a").x == 1596 && b.at("a").y == 24 && b.at("b").x == 1796 && b.at("b").y == 132);
  }
  { // what stays and what goes: the setting says who has the edge, in every corner
    for (bool low : {false, true})
      for (bool panelsFirst : {true, false})
        for (float away : {24.f, 100.f}) { // the panel wants the edge, or some way in
          Bench b;
          b.l.persistentFirst = panelsFirst;
          for (const char *k : {"m1", "m2", "m3"})
            b.l.get(k).toast = true;
          auto y = [&](float edge, float h) { return low ? 1080 - edge - h : edge; };
          b.put("panel", {1600, y(away, 70), 300, 70});
          b.run(1);
          for (const char *k : {"m1", "m2", "m3"})
            b.put(k, {1640, y(24, 36), 260, 36}), b.run(.3);
          b.run(1);
          b.apart();
          auto edge = [&](const char *k) { return low ? 1080 - b.at(k).b() : b.at(k).y; };
          check(edge("m1") < edge("m2") && edge("m2") < edge("m3"));
          check(panelsFirst ? edge("panel") < edge("m1") : edge("panel") > edge("m3"));
          check(edge(panelsFirst ? "panel" : "m1") == (panelsFirst ? away : 24));
          for (const char *k : {"m1", "m2", "m3"})
            b.l.hide(*b.l.find(k), b.t);
          b.run(1);
          check(edge("panel") == away); // and home again
        }
  }
  { // nonsense is ignored
    Bench b;
    b.put("a", {NAN, 0, 10, 10});
    b.put("b", {0, 0, 0, 10});
    b.put("c", {1e30f, 0, 10, 10});
    b.run();
    check(!b.l.find("a")->on && !b.l.find("b")->on && !b.l.find("c")->on);
  }
  { // anything at all: never overlapping, never off the screen
    std::mt19937 g(7);
    auto f = [&](float a, float z) { return std::uniform_real_distribution<float>(a, z)(g); };
    for (int round = 0; round < 3000; round++) {
      Bench b;
      b.l.mode = Mode(round % 2);
      b.l.persistentFirst = round % 3 != 0;
      char k[8];
      int n = 2 + round % 14;
      std::vector<Rect> pop;
      for (int i = 0; i < round % 4; i++)
        pop.push_back({f(0, 1700), f(0, 1000), f(30, 500), f(20, 200)});
      b.l.obstacles(pop, b.t);
      for (int i = 0; i < n; i++) {
        snprintf(k, 8, "%d", i);
        float w = f(20, 500), h = f(20, 300);
        b.l.get(k).toast = i % 5 == 4;
        b.l.get(k).corner = int(f(0, 8)) - 1 > 5 ? -1 : int(f(0, 6.9f)) - 1;
        b.put(k, {f(0, 1920 - w), f(0, 1080 - h), w, h});
      }
      b.run();
      b.apart();
      for (auto &e : b.l.all)
        if (e->shown) {
          Rect r{e->held.x + e->dx, e->held.y + e->dy, e->held.w, e->held.h};
          check(r.x >= -1 && r.y >= -1 && r.r() <= 1921 && r.b() <= 1081);
          for (auto &p : pop)
            check(!r.hits(p, -1.5f));
        }
    }
  }
  using C = std::chrono::steady_clock;
  for (int n : {10, 50}) { // cost
    Bench b;
    char k[8];
    for (int i = 0; i < n; i++) {
      snprintf(k, 8, "%d", i);
      b.put(k, {float(i % 2 ? 1600 : 20), 20, 200, 40});
    }
    auto t0 = C::now();
    for (int i = 0; i < 1000; i++) {
      b.l.dirty = true;
      b.l.run(b.t);
    }
    double full = std::chrono::duration<double, std::micro>(C::now() - t0).count() / 1000;
    auto e = b.l.find("1");
    t0 = C::now();
    for (int i = 0; i < 10000000; i++) {
      b.l.ask(*e, {1600, 20, 200, 40}, b.t);
    }
    printf("%d elements: new layout %.1f us, unchanged ask %.1f ns\n", n, full,
           std::chrono::duration<double, std::nano>(C::now() - t0).count() / 1e7);
  }
  puts("layout: passed");
}
