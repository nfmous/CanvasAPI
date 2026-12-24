// The tests outside the game, one function each. test.ps1 runs every part in a folder of
// its own. A part writes the scripts it needs, starts everything, and looks at the picture.
#include "stand_in.hpp"

// ---- made-up mods, as scripts --------------------------------------------------------

// Asks CanvasAPI for a place in the top right corner. NAME and HEIGHT are filled in.
const char *const asking = R"(
local Canvas = require("canvasapi")
vise.ui.on_hud(function()
    local vw = vise.ui.viewport_size()
    local x, y = Canvas.place("NAME", vw - 324, 24, 300, HEIGHT)
    vise.ui.draw_rect(x, y, 300, HEIGHT, 0.1, 0.1, 0.3, 0.9)
    vise.ui.draw_text(x + 10, y + 10, "NAME", 1, 1, 1, 1)
end))";

// The same in the bottom right corner, 200 wide.
const char *const askingBelow = R"(
local Canvas = require("canvasapi")
vise.ui.on_hud(function()
    local vw, vh = vise.ui.viewport_size()
    local x, y = Canvas.place("NAME", vw - 224, vh - 24 - HEIGHT, 200, HEIGHT)
    vise.ui.draw_rect(x, y, 200, HEIGHT, 0.1, 0.1, 0.3, 0.9)
    vise.ui.draw_text(x + 10, y + 10, "NAME", 1, 1, 1, 1)
end))";

// Knows nothing of CanvasAPI. plain_b also has a menu that covers much of the screen.
const char *const unaware = R"(
local menu = false
vise.events.on("test.menu", function(on) menu = on end)
vise.ui.on_hud(function()
    vise.ui.draw_rect(20, 24, 200, 50, 0.2, 0.3, 0.1, 0.9)
    vise.ui.draw_text(30, 40, "NAME", 1, 1, 1, 1)
    if menu and "NAME" == "plain_b" then
        for i = 1, 20 do
            vise.ui.draw_text(400, 200 + i * 30, "a menu row that is quite wide, as menus tend to be, so that it counts " .. i, 1, 1, 1, 1)
        end
    end
end))";

// Shows a new message three times a second.
const char *const busy = R"(
local Canvas = require("canvasapi")
local time = 0
vise.on_tick(function(dt) time += dt end)
vise.ui.on_hud(function()
    Canvas.place("busy_" .. math.floor(time / 0.3), 20, 700, 200, 30, { toast = true })
end))";

// A new message every 0.4 seconds, wanting the place where Demo.asi has its panel.
const char *const notes = R"(
local Canvas = require("canvasapi")
local TOAST = { toast = true }
local time, count, list = 0, 0, {}
vise.on_tick(function(dt)
    time += dt
    if time > count * 0.4 then
        count += 1
        table.insert(list, { text = "note " .. count, till = time + 1 })
    end
    if list[1] and time > list[1].till then table.remove(list, 1) end
end)
vise.ui.on_hud(function()
    local vw = vise.ui.viewport_size()
    for _, m in list do
        local x, y = Canvas.place(string.gsub(m.text, " ", "_"), vw - 264, 24, 240, 36, TOAST)
        vise.ui.draw_text(x, y, m.text, 1, 1, 1, 1)
    end
end))";

void addScript(const string &name, string text, const string &height = "") {
  for (auto [from, to] : {pair<string, string>{"NAME", name}, {"HEIGHT", height}})
    for (size_t at; (at = text.find(from)) != string::npos;)
      text.replace(at, from.size(), to);
  write("scripts/" + name + ".luau", text);
}

// ---- helpers -------------------------------------------------------------------------

const float Gap = 8; // CanvasAPI's own setting, at 1080 lines

const canvasapi_api_v1 *table(HMODULE host) {
  auto get = (const canvasapi_api_v1 *(__cdecl *)(uint32_t))GetProcAddress(host, "canvasapi_table");
  return get ? get(1) : nullptr;
}
const canvasapi_api_v1 *table() { return table(GetModuleHandleW(L"!!!CanvasAPI.asi")); }

vector<canvasapi_element> known() {
  vector<canvasapi_element> all(256);
  all.resize(table()->list(all.data(), int(all.size())));
  return all;
}
string readFile(const char *file) {
  ifstream f(file);
  return string((istreambuf_iterator<char>(f)), {});
}
bool contains(const string &text, const string &part) { return text.find(part) != string::npos; }

// Average time of one call, in microseconds.
double timed(int times, const function<void()> &f) {
  const double start = secs();
  for (int i = 0; i < times; i++)
    f();
  return (secs() - start) / times * 1e6;
}

// ---- parts: mods that ask --------------------------------------------------------------

void claims() {
  addScript("script_one", asking, "100");
  addScript("script_two", asking, "60");
  loadAll();
  play(1);
  // Demo.asi and two scripts all want the same corner.
  struct Panel {
    float y, h;
    bool plugin;
  };
  vector<Panel> panels{{Y("Demo plugin") - 24, 70, true}, {Y("script_one") - 10, 100}, {Y("script_two") - 10, 60}};
  sort(panels.begin(), panels.end(), [](auto &a, auto &b) { return a.y < b.y; });
  check(is(panels[0].y, 24));
  check(is(panels[1].y, panels[0].y + panels[0].h + Gap));
  check(is(panels[2].y, panels[1].y + panels[1].h + Gap));
  check(panels[0].plugin);
  shot("claims");
  puts("three mods stack");

  addScript("script_one", asking, "200"); // saving reloads it, larger now
  play(1.5);
  check(is(Y("script_one"), 112) && is(Y("script_two"), 102 + 200 + Gap + 10));
  puts("a reloaded script keeps its place, a larger size moves the next");

  fs::remove("scripts/script_one.luau");
  play(1.6);
  check(!shows("script_one") && is(Y("script_two"), 112));
  puts("a removed script's gap closes");

  addScript("script_one", asking, "100");
  play(1.5);
  check(is(Y("script_one"), 112) && is(Y("script_two"), 220));
  puts("and it returns to its old place");

  VW = 2560, VH = 1440;
  play(.6);
  check(is(X("script_two"), 2560 - 314) && is(Y("script_one"), 24 + 70 + Gap * 4 / 3 + 10));
  puts("another resolution");
}

// Nothing new may be drawn at the place it wishes for, not for one frame, when that is taken.
void arrival() {
  addScript("script_one", asking, "100");
  addScript("messages", notes);
  loadAll();
  int frames = 0, covering = 0;
  set<string> seen;
  for (double end = secs() + 5; secs() < end; frames++) {
    tick();
    draw();
    for (auto &d : last) {
      const bool message = d.text.find("note ") == 0;
      if (d.kind != 't' || !(message || d.text == "script_one" || d.text == "Simple plugin") || d.x < -1000)
        continue;
      seen.insert(d.text);
      covering += d.y < 24 + 70; // over Demo.asi's panel
    }
    Sleep(6);
  }
  printf("%d frames, %d new things, %d times one was drawn over the panel\n", frames, int(seen.size()), covering);
  check(seen.size() > 10 && seen.count("script_one") && seen.count("Simple plugin"));
  check(covering == 0);
  puts("new messages and panels are first seen where they belong");
}

void alone() {
  addScript("script_one", asking, "100");
  loadAll();
  play(1);
  check(is(Y("script_one"), 34) && is(X("script_one"), 1606) && is(Y("Demo plugin"), 48));
  puts("without CanvasAPI everybody draws where they want");
}

// Mods with the two lines only: no header, no library.
void nofile() {
  loadAll();
  play(2.5);
  shot("nofile");
  vector<pair<float, float>> panels{
      {Y("Demo plugin") - 24, 70.f}, {Y("Simple plugin") - 20, 60.f}, {Y("Simple script") - 14, 50.f}};
  sort(panels.begin(), panels.end());
  check(is(panels[0].first, 24));
  check(is(panels[1].first, 24 + panels[0].second + Gap));
  check(is(panels[2].first, panels[1].first + panels[1].second + Gap));
  puts("a plugin and a script without any file of their own stack");

  int simple = 0;
  for (auto &e : known()) {
    check(e.source != 2);
    simple += string(e.key).find("simple_") == 0;
  }
  check(simple == 2);
  puts("and are not captured a second time");

  auto place = (float(__cdecl *)(const char *, float *, float *, float, float, int))GetProcAddress(
      GetModuleHandleA("CanvasAPI.asi"), "canvasapi_place");
  check(place);
  printf("one call: %.2f us\n", timed(100000, [&] {
           float x = 20, y = 900;
           place("timing", &x, &y, 100, 30, 1);
         }));
}

void nofilealone() {
  loadAll();
  play(1);
  check(is(Y("Simple plugin"), 44) && is(Y("Simple script"), 38) && is(X("Simple script"), 1610));
  puts("without CanvasAPI, and without its library, both draw where they want");
}

// CanvasAPI starts after the mods, and under another file name.
void late() {
  addScript("script_one", asking, "100");
  fs::rename("plugins/!!!CanvasAPI.asi", "later.asi");
  loadAll();
  play(1);
  check(is(Y("script_one"), 34));
  check(!canvasapi::active());

  fs::rename("later.asi", "plugins/Another name.asi");
  auto mod = make_unique<Mod>();
  mod->m = LoadLibraryW(fs::absolute("plugins/Another name.asi").c_str());
  mod->api = hostTable(mod.get());
  check(mod->m);
  vise_plugin_info_v1 info{sizeof info};
  check(((vise_plugin_entry_fn)GetProcAddress(mod->m, "vise_plugin_init"))(&mod->api, &info) == VISE_OK);
  play(2.5);
  const float a = Y("Demo plugin") - 24, b = Y("script_one") - 10;
  check(is(min(a, b), 24) && fabs(a - b) > 70);
  check(canvasapi::active());
  puts("clients find a host that starts after them, whatever its file is called");

  printf("one search for the host: %.0f us\n", timed(200, [] { canvasapi::find(); }));
  const size_t note = logText.find("loaded after ");
  check(note != string::npos && logText.find("Demo.asi", note) != string::npos);
  puts("and it names who was earlier");
}

// ---- parts: the game's notices ------------------------------------------------------------

void popups() {
  Game game;
  addScript("script_two", asking, "60");
  loadAll();
  play(1);
  check(is(Y("Demo plugin"), 48) && is(Y("script_two"), 112));
  check(!contains(logText, "loaded after "));

  game.make(1, 3000, 40, 700, 160, Game::Picture); // 1500 20 350 80 on this screen
  game.make(2, 3040, 60, 200, 40, Game::Text);
  game.count(3);
  play(.08);
  const bool sliding = Y("Demo plugin") > 48.5f && Y("Demo plugin") < 131;
  play(.4);
  check(sliding);
  check(is(Y("Demo plugin"), 100 + Gap + 24) && is(Y("script_two"), 108 + 70 + Gap + 10));
  last.push_back({'r', 1500, 20, 350, 80, 1, 1, 1, .9f});
  shot("popup");
  puts("a pop-up of the game pushes both away, sliding");

  game.count(1);
  play(.15);
  check(is(Y("Demo plugin"), 132));
  play(.8);
  check(is(Y("Demo plugin"), 48) && is(Y("script_two"), 112));
  puts("and they come back");

  game.make(1, 0, 0, 3840, 2160, Game::Picture); // a full screen tint
  game.count(2);
  play(.4);
  check(is(Y("Demo plugin"), 48));
  game.make(1, 3000, 40, 700, 160, Game::Container);
  play(.4);
  check(is(Y("Demo plugin"), 48));
  puts("empty containers and full screen tints do nothing");
}

// Two mods in the corner where the game shows its notices and button prompts.
void corner() {
  Game game;
  addScript("gauge", askingBelow, "90");
  addScript("clock", askingBelow, "50");
  loadAll();
  play(1.5);
  auto gauge = [] { return ss::Rect{X("gauge") - 10, Y("gauge") - 10, 200, 90}; };
  auto clock = [] { return ss::Rect{X("clock") - 10, Y("clock") - 10, 200, 50}; };
  const auto gaugeHome = gauge(), clockHome = clock();
  check(shows("gauge") && shows("clock") && !gaugeHome.hits(clockHome));
  shot("corner");
  puts("two mods share the bottom right corner");

  auto clearOf = [&](const vector<ss::Rect> &notices) {
    if (!shows("gauge") || !shows("clock") || gauge().hits(clock()))
      return false;
    for (auto &n : notices)
      if (gauge().hits(n) || clock().hits(n))
        return false;
    return true;
  };
  game.make(1, 2984, 1944, 784, 160, Game::Picture); // sizes and places as seen in the game
  game.count(2);
  play(.6);
  check(clearOf({{1492, 972, 392, 80}}));
  last.push_back({'r', 1492, 972, 392, 80, 1, 1, 1, .9f});
  shot("corner-notice");
  puts("a notice moves both");
  game.count(1);
  play(1);
  check(gauge().close(gaugeHome, 1.6f) && clock().close(clockHome, 1.6f));
  puts("and back");

  // Button prompts, one after another and changing width. Up to three show at a time.
  const ss::Rect prompts[] = {{3597, 2022, 92, 104},
                              {3575, 2022, 114, 104},
                              {3534, 1814, 155, 104},
                              {3541, 1918, 148, 104},
                              {3456, 1814, 233, 104}};
  vector<ss::Rect> now;
  for (int i = 0; i < 5; i++) {
    const auto &p = prompts[i];
    game.make(i % 3 + 1, p.x, p.y, p.w, p.h, Game::Text);
    now.resize(max<size_t>(now.size(), i % 3 + 1));
    now[i % 3] = {p.x / 2, p.y / 2, p.w / 2, p.h / 2};
    game.count(uint32_t(now.size()) + 1);
    play(1); // a place that comes free is taken again after half a second, then the slide
    check(clearOf(now));
  }
  shot("corner-prompts");
  game.count(1);
  play(1);
  check(gauge().close(gaugeHome, 1.6f) && clock().close(clockHome, 1.6f));
  puts("nothing covers a run of button prompts, and both return");
}

// ---- parts: mods that do not ask ------------------------------------------------------------

void capture() {
  addScript("plain_a", unaware);
  addScript("plain_b", unaware);
  addScript("script_two", asking, "60");
  auto event = [](const char *name, const char *value) { emit(nullptr, view(name), view(value), 0); };
  auto scriptsAtHome = [] { return is(Y("plain_a"), 40) && is(Y("plain_b"), 40); };
  loadAll();
  play(.6);
  check(scriptsAtHome() && is(Y("Plain plugin"), 40));

  // Two scripts at the same place, top left; a plugin over the claims, top right.
  play(1.6);
  shot("capture");
  check(is(fabs(Y("plain_a") - Y("plain_b")), 58) && is(min(Y("plain_a"), Y("plain_b")), 40));
  puts("two unaware scripts in one place are told apart and stacked");

  check(is(Y("Demo plugin"), 48) && is(Y("script_two"), 112));
  check(is(Y("Plain plugin"), 170 + 10) && is(Y("right"), 202));
  bool line = false, clip = false;
  for (auto &d : last) {
    line |= d.kind == 'l' && is(d.y, 225);
    clip |= d.kind == 'c' && is(d.y, 170);
  }
  check(line && clip);
  puts("an unaware plugin is moved whole, below the claims");

  string keys;
  for (auto &e : known())
    keys += string(e.key) + "\n";
  check(contains(keys, "plain_a.luau@top left") && contains(keys, "PlainHud.asi@top right"));
  check(!contains(keys, "script_two.luau@") && !contains(keys, "Demo.asi@"));
  puts("each known by its file; claims are not captured twice");

  event("test.plain", "3"); // PlainHud: panel and menu
  play(1);
  check(is(Y("Plain plugin"), 40) && is(Y("Plain menu"), 150));
  puts("a mod with its menu open is left alone");

  event("test.plain", "5"); // PlainHud: panel and something that moves
  play(2.5);
  float moving = 0;
  for (auto &d : last)
    if (d.kind == 'r' && is(d.w, 40))
      moving = d.y;
  check(is(moving, 10) && is(Y("Plain plugin"), 180));
  puts("things that move are left alone");

  event("test.menu", "true");
  play(1);
  check(scriptsAtHome());
  puts("the same for one script's menu");
  event("test.menu", "false");
  play(2);

  table()->option("Capture", 0, 1);
  play(1);
  check(scriptsAtHome() && is(Y("Plain plugin"), 40));
  puts("one switch turns it off");
}

// A mod that asks for its place and also opens a settings sheet over its own corner.
const char *const withSheet = R"(
local Canvas = require("canvasapi")
local open = false
vise.events.on("test.sheet", function(on) open = on end)
vise.ui.on_hud(function()
    local vw, vh = vise.ui.viewport_size()
    local x, y = Canvas.place("NAME", vw - 424, vh - 24 - 180, 400, 180)
    vise.ui.draw_rect(x, y, 400, 180, 0.1, 0.1, 0.3, 0.9)
    vise.ui.draw_text(x + 10, y + 10, "NAME", 1, 1, 1, 1)
    if open then
        vise.ui.draw_rect(vw - 624, 24, 600, vh - 48, 0, 0, 0, 0.9, 28)
        vise.ui.draw_text(vw - 600, 60, "settings", 1, 1, 1, 1)
    end
end))";

void panels() {
  addScript("gauge", withSheet);
  addScript("clock", asking, "50");
  addScript("plain_a", unaware);
  auto event = [](const char *name, const char *value) { emit(nullptr, view(name), view(value), 0); };
  auto at = [](const char *name, float w, float h) { return ss::Rect{X(name) - 10, Y(name) - 10, w, h}; };
  auto boxes = [&] {
    return vector<ss::Rect>{at("gauge", 400, 180), at("clock", 300, 50), {X("plain_a") - 10, Y("plain_a") - 16, 200, 50}};
  };
  loadAll();
  play(2.5);
  const auto home = boxes();
  auto apart = [&](const ss::Rect &panel) {
    const auto now = boxes();
    for (size_t i = 0; i < now.size(); i++) {
      if (now[i].hits(panel) || !now[i].inside({0, 0, VW, VH}))
        return false;
      for (size_t j = 0; j < i; j++)
        if (now[i].hits(now[j]))
          return false;
    }
    return true;
  };
  auto allHome = [&] {
    const auto now = boxes();
    for (size_t i = 0; i < now.size(); i++)
      if (!now[i].close(home[i], 1.6f))
        return false;
    return true;
  };
  const ss::Rect right{VW - 624, 24, 600, VH - 48}, left{24, 24, 420, 400};

  event("test.plain", "9");
  play(1);
  shot("panel-right");
  check(apart(right));
  event("test.plain", "1");
  play(1.5);
  check(allHome());
  puts("everything moves aside for another mod's settings, and back");

  event("test.plain", "17");
  play(1);
  shot("panel-left");
  check(apart(left));
  event("test.plain", "1");
  play(1.5);
  check(allHome());
  puts("the same for a panel on the other side");

  event("test.sheet", "true");
  play(1);
  shot("panel-own");
  check(apart(right));
  const auto still = boxes();
  for (int i = 0; i < 20; i++) {
    play(.05);
    const auto now = boxes();
    for (size_t k = 0; k < now.size(); k++)
      check(now[k].close(still[k], .6f));
  }
  event("test.sheet", "false");
  play(1.5);
  check(allHome());
  puts("a mod's own settings push its own element aside too, and nothing jitters");

  event("test.plain", "33");
  play(1);
  check(allHome());
  puts("a tint over the whole screen and cinema bars move nothing");
  event("test.plain", "1");

  key(122);
  play(1);
  check(allHome());
  puts("nor does CanvasAPI's own menu");
}

// ---- parts: what goes wrong elsewhere ------------------------------------------------------------

using PlaceFn = float (*)(const char *, float *, float *, float, float, int);
float ask(const char *key, float &x, float &y, float w, float h, int message = 0) {
  static auto f = (PlaceFn)GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_place");
  return f(key, &x, &y, w, h, message);
}
bool isKnown(const string &key) {
  for (auto &e : known())
    if (key == e.key)
      return true;
  return false;
}

// A large panel with a background that sticks out by LEFT, TOP, RIGHT and BOTTOM.
const char *const wideBackground = R"(
local Canvas = require("canvasapi")
local on = false
vise.events.on("test.only", function(name) on = name == "NAME" end)
vise.ui.on_hud(function()
    if not on then return end
    local vw, vh = vise.ui.viewport_size()
    local x, y = Canvas.place("NAME", vw - 624, vh - 500, 400, 300)
    vise.ui.draw_rect(x - LEFT, y - TOP, 400 + LEFT + RIGHT, 300 + TOP + BOTTOM, 0, 0, 0, 0.9)
    vise.ui.draw_text(x, y, "NAME", 1, 1, 1, 1)
end))";

void backgrounds() {
  const map<string, array<int, 4>> all{
      {"pad", {20, 20, 20, 20}}, {"shadow", {150, 150, 150, 150}}, {"header", {30, 120, 30, 10}}};
  for (auto &[name, out] : all) {
    string s = wideBackground;
    int i = 0;
    for (const char *side : {"LEFT", "TOP", "RIGHT", "BOTTOM"}) {
      for (size_t at; (at = s.find(side)) != string::npos;)
        s.replace(at, strlen(side), to_string(out[i]));
      i++;
    }
    addScript(name, s);
  }
  write("scripts/large.luau", R"(
local on = false
vise.events.on("test.only", function(name) on = name == "large" end)
vise.ui.on_hud(function()
    if not on then return end
    vise.ui.draw_rect(20, 24, 520, 300, 0, 0, 0, 0.9)
    vise.ui.draw_text(30, 40, "large", 1, 1, 1, 1)
end))");
  loadAll();
  play(.5);
  for (string name : {"pad", "shadow", "header", "large"}) {
    emit(nullptr, view("test.only"), view("\"\""), 0);
    play(1.2); // the place of the one before is free again
    emit(nullptr, view("test.only"), view("\"" + name + "\""), 0);
    play(.3);
    const float x = X(name), y = Y(name);
    check(name == "large" ? is(x, 30) && is(y, 40) : is(x, VW - 624) && is(y, VH - 500));
    for (int i = 0; i < 60; i++) {
      play(.04);
      check(is(X(name), x) && is(Y(name), y));
    }
    printf("%s: a panel is not chased away by its own background\n", name.c_str());
  }
}

void slowFrames() {
  addScript("s_one", asking, "60");
  addScript("s_two", asking, "60");
  loadAll();
  play(2);
  const float one = Y("s_one"), two = Y("s_two"), demo = Y("Demo plugin");
  auto still = [&] { return is(Y("s_one"), one) && is(Y("s_two"), two) && is(Y("Demo plugin"), demo); };
  check(still() && one != two);
  for (int ms : {220, 300, 1500, 3500}) {
    Sleep(ms);
    for (int i = 0; i < 50; i++) {
      tick();
      draw();
      check(still());
      Sleep(16);
    }
  }
  puts("a hitch of up to 3.5 seconds: nothing blinks or jumps");
  for (const double end = secs() + 7; secs() < end; Sleep(15)) {
    draw();
    check(still());
  }
  for (int i = 0; i < 90; i++) {
    tick();
    draw();
    check(still());
    Sleep(15);
  }
  puts("drawing without ticks for 7 seconds: the same");
}

void slowPanel() { // an open menu at 5 frames a second
  addScript("s_one", asking, "60");
  addScript("gauge", withSheet);
  loadAll();
  play(2);
  emit(nullptr, view("test.sheet"), view("true"), 0);
  auto slow = [](double s, const function<void()> &each) {
    for (const double end = secs() + s; secs() < end; Sleep(195)) {
      tick();
      draw();
      each();
    }
  };
  slow(3, [] {});
  const float x = X("s_one");
  check(x + 290 < VW - 624);
  slow(5, [&] { check(is(X("s_one"), x)); });
  puts("an open menu at 5 frames a second is kept clear all the time");
}

void names() {
  const string longName(100, 'k');
  const vector<string> keys{"a|b", "a;b", longName + "1", longName + "2", "a\\\"b", "[x", "", " c", "my mod"};
  for (size_t i = 0; i < keys.size(); i++) {
    string s = R"(
local Canvas = require("canvasapi")
vise.ui.on_hud(function()
    local x, y = Canvas.place("KEY", 20, 24, 200, 50)
    vise.ui.draw_text(x, y, "<INDEX>", 1, 1, 1, 1)
end))";
    s.replace(s.find("KEY"), 3, keys[i]);
    s.replace(s.find("INDEX"), 5, to_string(i));
    write("scripts/name" + to_string(i) + ".luau", s);
  }
  // Settings from last time: a name that looks like a heading must not end the list, and nonsense is left out.
  write("plugins/CanvasAPI.ini", "[General]\nMargin = nan\nGap = inf\n[Elements]\n[x | [x | -1 | -1 | 0\n"
                                 "demo_plugin | Demo plugin | -1 | 3 | 0\n");
  loadAll();
  play(2.5);
  set<int> places;
  for (size_t i = 0; i < keys.size(); i++)
    places.insert(int(Y("<" + to_string(i) + ">")));
  check(places.size() == keys.size() && *places.begin() > 0);
  puts("whatever a script calls its element, it gets a place of its own");
  check(X("Demo plugin") < 400 && Y("Demo plugin") > 540);
  check(table()->option("Margin", 0, 0) == 24 && table()->option("Gap", 0, 0) == 8);
  puts("a name in brackets and values that are no numbers do not spoil the settings");

  // Plugins' keys go through the same treatment.
  float x = 900, y1 = 20, y2 = 20;
  for (int i = 0; i < 2; i++)
    x = 900, y1 = 20, ask((longName + "1").c_str(), x, y1, 90, 30), x = 900, y2 = 20,
    ask((longName + "2").c_str(), x, y2, 90, 30);
  check(y1 != y2);
  puts("the same for plugins");
}

void oldMessages() {
  write("scripts/both.luau", R"(
local Canvas = require("canvasapi")
local t = 0
vise.on_tick(function(dt) t += dt end)
vise.ui.on_hud(function() if t > 1 and t < 2 then Canvas.place("shared", 100, 100, 200, 40, { toast = true }) end end))");
  loadAll();
  play(.1);
  float x = 100, y = 100;
  ask("shared", x, y, 200, 40, 1);
  for (int i = 0; i < 700; i++) { // against the guide, but it must not lock others out
    x = 20, y = 24;
    ask(("message_" + to_string(i)).c_str(), x, y, 200, 40, 1);
    if (i % 20 == 0)
      play(.01);
  }
  addScript("late_one", asking, "50"); // comes when there is no room for more
  play(15);
  check(isKnown("late_one") && Y("late_one") > 100);
  puts("hundreds of old messages do not keep others out");
  x = 100, y = 100;
  ask("shared", x, y, 200, 40, 1);
  check(isKnown("shared"));
  puts("a message known to a plugin and a script is still there after it was forgotten");
}

// ---- parts: the player's menu ------------------------------------------------------------------

void menu() {
  addScript("script_two", asking, "60");
  loadAll();
  play(1);
  if (hub()) {
    key(VK_F6);
    play(.4);
    check(shows("CanvasAPI") && shows("CanvasAPI.asi"));
    shot("hub");
    key(VK_F6);
    play(.4);
    puts("a menu hub lists the menu");
  }

  key(VK_F11);
  play(.2);
  check(shows("Make way for the game") && shows("script_two"));
  for (int i = 0; i < 7; i++) // past the six settings, to the second element
    key(VK_DOWN);
  shot("menu");
  key(VK_UP, VISE_KEY_MOD_SHIFT);
  play(.4);
  key(VK_ESCAPE);
  play(.1);
  check(!shows("Make way") && is(Y("script_two"), 34) && is(Y("Demo plugin"), 92 + 24));
  puts("order changes by keyboard");

  for (string name : {"onebind.v1.pad", "modhub.v1.pad"}) { // B on a controller closes it
    key(VK_F11);
    for (const char *buttons : {"0", "32"}) {
      check(shows("Make way for the game"));
      emit(nullptr, view(name), view(buttons), 0);
      play(.2);
    }
    check(!shows("Make way"));
  }
  puts("and it listens to a controller");

  auto nextCorner = [] {
    key(VK_F11);
    key(VK_RIGHT);
    key(VK_ESCAPE);
  };
  nextCorner();
  play(.8);
  check(is(X("script_two"), 34));
  puts("corner changes");
  string saved = readFile("plugins/CanvasAPI.ini");
  check(contains(saved, "script_two | script_two | 0 | 0 | 0"));
  check(contains(saved, "demo_plugin | Demo plugin | 1 | -1 | 0"));
  puts("and it is saved");

  addScript("busy", busy);
  play(3);
  nextCorner();
  play(2);
  saved = readFile("plugins/CanvasAPI.ini");
  check(contains(saved, "script_two | script_two | 0 | 1 | 0") && !contains(saved, "busy_"));
  puts("also while new messages keep coming");
}

void restart() {
  addScript("script_two", asking, "60");
  write("plugins/CanvasAPI.ini", "[General]\nMenuKey = 122\nLineUp = 1\n"
                                 "[Elements]\n"
                                 "script_two | Mine | 0 | 3 | 0\n"
                                 "demo_plugin | Demo plugin | 1 | 3 | 0\n"
                                 "broken\n");
  loadAll();
  play(1);
  check(is(X("script_two"), 34) && is(Y("script_two"), 1080 - 24 - 60 + 10));
  check(is(Y("Demo plugin"), 1080 - 24 - 60 - Gap - 70 + 24));
  puts("the player's choices survive a restart");
}

// ---- parts: demo, cost, stress -------------------------------------------------------------------

void demo() {
  loadAll();
  play(9.5);
  shot("demo");
  check(shows("Demo panel, row 2") && shows("Demo panel, low") && shows("Message 5") && shows("Message 6"));
  check(Y("Demo panel, row 1") < Y("Message 5") && Y("Demo panel, low") > Y("Message 6"));
  puts("the demo: what stays keeps the edge, messages after it");
  key(VK_F11);
  key(VK_DOWN);
  shot("demo-menu");
  key(VK_RETURN); // Persistent on top: off
  key(VK_ESCAPE);
  play(1);
  shot("demo-messages-first");
  auto order = [](bool low) { // the panel is further from the edge than every message there
    const float panel = Y(low ? "Demo panel, low" : "Demo panel, row 1");
    int messages = 0;
    for (auto &d : last)
      if (d.kind == 't' && d.a > .01f && d.text.find("Message ") == 0 && (d.y > VH / 2) == low) {
        messages++;
        if (low ? d.y < panel : d.y > panel)
          return false;
      }
    return messages > 0;
  };
  check(order(false) && order(true));
  check(contains(readFile("plugins/CanvasAPI.ini"), "PersistentFirst = 0"));
  puts("and the other way round, switched and saved from the menu");
}

// Checks nothing: prints what CanvasAPI costs.
void cost() {
  loadAll();
  play(1);
  keep = false;
  const auto host = GetModuleHandleW(L"!!!CanvasAPI.asi");
  const auto *canvas = table();
  Entry hud{}, ticker{};
  for (auto &e : entries)
    if (e.mod->m == host && e.kind == 'h')
      hud = e;
    else if (e.mod->m == host && e.kind == 't')
      ticker = e;
  auto d = pluginTable();
  auto hostFrame = [&] {
    d = pluginTable();
    ((vise_hud_fn)hud.fn)(hud.user, &d);
  };
  auto hostTick = [&] { ((vise_tick_fn)ticker.fn)(ticker.user, .01); };

  int id[50];
  float out[3];
  for (int i = 0; i < 50; i++)
    id[i] = canvas->open(("cost" + to_string(i)).c_str(), nullptr, nullptr);
  const double one = timed(1000000, [&] { canvas->place(id[0], 1600, 20, 200, 20, nullptr, out); });
  printf("an unchanged place() from C++: %.0f ns\n", one * 1000);
  for (int n : {0, 10, 50}) {
    auto placeAll = [&] {
      for (int i = 0; i < n; i++)
        canvas->place(id[i], i % 2 ? 1600.f : 20.f, 20, 200, 20, nullptr, out);
    };
    for (int i = 0; i < 100; i++) {
      placeAll();
      tick();
      hostFrame();
      Sleep(1);
    }
    const double places = timed(2000, placeAll), frames = timed(2000, hostFrame), ticks = timed(2000, hostTick);
    printf("%d claims: all place() %.1f us, the host per frame %.1f us, per tick %.1f us\n", n, places, frames, ticks);
  }

  auto unawarePlugin = [&] {
    hostFrame();
    for (int i = 0; i < 200; i++)
      d.draw_rect(nullptr, 1600.f + i % 20 * 10, 20.f + i / 20 * 10, 9, 9, 1, 1, 1, 1, 0);
  };
  auto settle = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      unawarePlugin();
      Sleep(8);
    }
  };
  auto scripts = [] { scriptsDraw(0); };
  settle(200);
  const double with = timed(4000, unawarePlugin);
  canvas->option("Capture", 0, 1);
  settle(50);
  const double without = timed(4000, unawarePlugin);
  printf("200 drawing calls of an unaware plugin: %.1f us captured, %.1f us not\n", with, without);

  canvas->option("Capture", 1, 1);
  play(.5);
  const double scriptsWith = timed(3000, scripts);
  canvas->option("Capture", 0, 1);
  play(.5);
  const double scriptsWithout = timed(3000, scripts);
  printf("the demo scripts' drawing: %.1f us captured, %.1f us not\n", scriptsWith, scriptsWithout);
}

// Drawing and ticks at the same time on two threads, as in the game.
void stress() {
  addScript("script_one", asking, "(60 + math.floor(vise.perf.now_ms() / 140) % 5 * 20)");
  addScript("plain_a", unaware);
  addScript("plain_b", unaware);
  loadAll();
  atomic<bool> stop{false};
  thread painter([&] {
    while (!stop) {
      draw();
      Sleep(1);
    }
  });
  int ticks = 0;
  for (double end = secs() + 6; secs() < end; ticks++) {
    tick();
    if (ticks % 40 == 0) // PlainHud keeps switching its menu and the thing that moves
      emit(nullptr, view("test.plain"), view(ticks % 80 ? "7" : "1"), 0);
    Sleep(1);
  }
  stop = true;
  painter.join();
  play(1.5);
  printf("%d ticks beside drawing on another thread\n", ticks);
  check(shows("script_one") && shows("Demo plugin"));
}

const map<string, void (*)()> parts{
    {"claims", claims},   {"arrival", arrival}, {"alone", alone},   {"nofile", nofile},   {"nofilealone", nofilealone},
    {"late", late},       {"popups", popups},   {"corner", corner}, {"capture", capture}, {"menu", menu},   {"panels", panels},
    {"backgrounds", backgrounds}, {"slowframes", slowFrames}, {"slowpanel", slowPanel}, {"names", names}, {"messages", oldMessages},
    {"restart", restart}, {"demo", demo},       {"cost", cost},     {"stress", stress},
};

extern "C" __declspec(dllexport) int run(const char *what) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  auto part = parts.find(what);
  if (part == parts.end()) {
    puts("unknown part");
    return 2;
  }
  part->second();
  puts("Passed");
  return 0;
}
