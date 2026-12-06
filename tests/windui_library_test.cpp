// Host test: g++ -std=c++20 -Isrc/replay tests/windui_library_test.cpp -o /tmp/wt && /tmp/wt /tmp/windui_commands.jsonl
// then:      python3 tests/check_json.py /tmp/windui_commands.jsonl
#include "WindUiLibrary.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
using namespace bedrockreplay::windui;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Mock : Backend {
    bool isReady = true; int next = 100; int opens = 0, closes = 0;
    struct Cmd { std::string method, payload; bool persistent; };
    std::vector<Cmd> cmds; std::map<int, std::pair<Callback, void*>> handlers; std::vector<int> offs;
    bool ready() override { return isReady; }
    int nextId() override { return ++next; }
    void command(const char* m, const std::string& p, bool persist) override { cmds.push_back({m, p, persist}); }
    void on(int id, Callback cb, void* u) override { handlers[id] = {cb, u}; }
    void off(int id) override { offs.push_back(id); handlers.erase(id); }
    void open() override { ++opens; }
    void close() override { ++closes; }
    void setOverlaySize(int, int) override {}
    void fire(int id, const char* v = "") { auto it = handlers.find(id); if (it != handlers.end()) it->second.first(id, v, it->second.second); }
    int find(const std::string& method, const std::string& needle, int nth = 0) const {
        for (const auto& c : cmds) if (c.method == method && c.payload.find(needle) != std::string::npos && nth-- == 0)
            return std::atoi(c.payload.c_str() + c.payload.find("\"id\":") + 5);
        return -1;
    }
    int count(const std::string& method) const { int n = 0; for (const auto& c : cmds) n += c.method == method; return n; }
};
static std::vector<Row> rows() {
    return {{"/r/Alpha.playback", "Alpha", "World \"A\"", "1:00 | 1 MB | today"},
            {"/r/Beta\nline.playback", "Be\"ta\\\n\xE2\x9C\x93", "Wörld", "2:00 | 2 MB | today"}};
}
int main(int argc, char** argv) {
    { Mock m; m.isReady = false; Library lib; CHECK(!lib.open(m, rows(), false)); CHECK(m.cmds.empty()); CHECK(!lib.active()); }

    Mock m; Library lib;
    CHECK(lib.open(m, rows(), false)); CHECK(lib.active()); CHECK(m.opens == 1);
    CHECK(m.count("window.create") == 1 && m.count("tab.create") == 1 && m.count("container.create") == 2);
    CHECK(m.cmds[0].method == "window.create" && m.cmds[0].payload.find("\"Title\":\"Recordings\"") != std::string::npos);
    Action a; CHECK(!lib.poll(a));

    m.fire(m.find("element.create", "\"Title\":\"Play\"", 0)); CHECK(lib.poll(a) && a.kind == ActionKind::Play && a.path == "/r/Alpha.playback");
    m.fire(m.find("element.create", "\"Title\":\"Edit camera\"", 1)); CHECK(lib.poll(a) && a.kind == ActionKind::Edit && a.path == "/r/Beta\nline.playback");
    CHECK(!lib.poll(a));

    m.fire(m.find("element.create", "\"Title\":\"Refresh\"")); CHECK(lib.poll(a) && a.kind == ActionKind::Refresh);
    m.fire(m.find("element.create", "\"Title\":\"Import replay\"")); CHECK(lib.poll(a) && a.kind == ActionKind::Import);
    const int sort = m.find("element.create", "\"Title\":\"Sort by\"");
    m.fire(sort, "Name"); CHECK(lib.poll(a) && a.kind == ActionKind::SortName);
    m.fire(sort, "Newest"); CHECK(lib.poll(a) && a.kind == ActionKind::SortNewest);

    const int save0 = m.find("element.create", "\"Title\":\"Save name\"", 0), in0 = m.find("element.create", "\"Title\":\"Rename\"", 0);
    m.fire(save0); CHECK(!lib.poll(a));
    m.fire(in0, "Better name"); CHECK(!lib.poll(a));
    m.fire(save0); CHECK(lib.poll(a) && a.kind == ActionKind::Rename && a.path == "/r/Alpha.playback" && a.text == "Better name");
    m.fire(in0, ""); m.fire(save0); CHECK(!lib.poll(a));

    const int del0 = m.find("element.create", "\"Title\":\"Delete\"", 0);
    m.fire(del0); CHECK(!lib.poll(a)); CHECK(m.count("modal.create") == 1); CHECK(m.count("modal.action") == 1);
    std::string modal; for (const auto& c : m.cmds) if (c.method == "modal.create") modal = c.payload;
    CHECK(modal.find("Delete replay?") != std::string::npos);
    const auto bpos = modal.find("\"buttons\":[{\"id\":");
    const int cancelId = std::atoi(modal.c_str() + bpos + 17);
    const auto cpos = modal.find("{\"id\":", bpos + 20);
    const int confirmId = std::atoi(modal.c_str() + cpos + 6);
    m.fire(cancelId); CHECK(!lib.poll(a));
    m.fire(confirmId); CHECK(lib.poll(a) && a.kind == ActionKind::Delete && a.path == "/r/Alpha.playback" && a.text.empty());

    const int winId = std::atoi(m.cmds[0].payload.c_str() + 6);
    m.fire(-winId * 10 - 3); CHECK(lib.poll(a) && a.kind == ActionKind::Closed);

    const int oldPlay = m.find("element.create", "\"Title\":\"Play\"", 0); const int closesBefore = m.closes;
    lib.rebuild({rows()[0]}, true);
    CHECK(m.count("window.create") == 2); CHECK(m.closes == closesBefore); CHECK(m.handlers.count(oldPlay) == 0);
    m.fire(oldPlay); CHECK(!lib.poll(a));
    CHECK(m.count("window.action") >= 3);
    const int newPlay = m.find("element.create", "\"Title\":\"Play\"", 2);
    m.fire(newPlay); CHECK(lib.poll(a) && a.kind == ActionKind::Play);
    CHECK(m.find("element.create", "\"Value\":\"Name\"") != -1);

    { Mock e; Library l2; CHECK(l2.open(e, {}, false)); CHECK(e.find("element.create", "No recordings yet") != -1); CHECK(e.count("container.create") == 0); }

    lib.notify("Recordings", "Replay renamed"); CHECK(m.count("notify") == 1);
    lib.close(); CHECK(!lib.active()); CHECK(m.closes == closesBefore + 1);
    m.fire(newPlay); CHECK(!lib.poll(a)); lib.notify("x", "y"); CHECK(m.count("notify") == 1);

    if (argc > 1) { std::ofstream out(argv[1]); for (const auto& c : m.cmds) out << c.payload << '\n'; }
    std::printf(failures ? "%d FAILED\n" : "all WindUI library tests passed\n", failures);
    return failures ? 1 : 0;
}
