#pragma once

// Client side of the optional WindUIBE integration for the Recordings library.
// Contains no Android / ImGui dependency so it can be unit-tested on a PC with a mock Backend.
// The real Backend (dlsym onto WindUIBE's exported C ABI) lives in WindUiLibrary.cpp.

#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace bedrockreplay::windui {

using Callback = void (*)(int elementId, const char* value, void* userdata);

class Backend {
public:
    virtual ~Backend() = default;
    virtual bool ready() = 0;
    virtual int nextId() = 0;
    virtual void command(const char* method, const std::string& payloadJson, bool persistent) = 0;
    virtual void on(int id, Callback callback, void* userdata) = 0;
    virtual void off(int id) = 0;
    virtual void open() = 0;
    virtual void close() = 0;
    virtual void setOverlaySize(int widthDp, int heightDp) = 0;
};

inline std::string quote(const std::string& text) {
    std::string out = "\"";
    for (const unsigned char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                out += buffer;
            } else {
                out += static_cast<char>(c);  // UTF-8 passes through unchanged
            }
        }
    }
    return out + "\"";
}

struct Row {
    std::string path;     // opaque key handed back in actions
    std::string name;     // replay name (file stem)
    std::string world;    // world name
    std::string details;  // preformatted "2:31 | 4.2 MB | 2026-12-05 15:42"
};

enum class ActionKind { Play, Edit, Rename, Delete, Refresh, Import, SortNewest, SortName, Closed };

struct Action {
    ActionKind kind{};
    std::string path;
    std::string text;
};

class Library {
public:
    static constexpr int WidthDp = 680;
    static constexpr int HeightDp = 450;

    ~Library() { close(); }

    bool active() const {
        std::scoped_lock lock(mMutex);
        return mBackend != nullptr;
    }

    // Builds and opens the window. Returns false (nothing shown) when the backend is not ready.
    bool open(Backend& backend, const std::vector<Row>& rows, bool sortByName) {
        if (!backend.ready()) return false;
        tearDown();
        std::scoped_lock lock(mMutex);
        mBackend = &backend;
        build(rows, sortByName);
        return true;
    }

    // Replaces the window contents (after a rename, delete, refresh or sort change).
    void rebuild(const std::vector<Row>& rows, bool sortByName) {
        Backend* backend = nullptr;
        {
            std::scoped_lock lock(mMutex);
            backend = mBackend;
        }
        if (!backend) return;
        tearDown(false);  // keep the overlay visible while its contents are swapped
        std::scoped_lock lock(mMutex);
        mBackend = backend;
        build(rows, sortByName);
    }

    void close() {
        tearDown();
        std::scoped_lock lock(mMutex);
        mBackend = nullptr;
        mQueue.clear();
    }

    void notify(const std::string& title, const std::string& message) {
        std::scoped_lock lock(mMutex);
        if (!mBackend) return;
        mBackend->command("notify",
            "{\"Title\":" + quote(title) + ",\"Content\":" + quote(message) + ",\"Duration\":3}", false);
    }

    // Render thread: next user action, if any.
    bool poll(Action& out) {
        for (;;) {
            Action action;
            {
                std::scoped_lock lock(mMutex);
                if (mQueue.empty()) return false;
                action = mQueue.front();
                mQueue.pop_front();
            }
            if (action.kind == ActionKind::Delete && action.text == "ask") {
                showDeleteDialog(action.path);
                continue;
            }
            out = std::move(action);
            return true;
        }
    }

    // Entry point for WindUIBE callbacks (Android UI thread).
    void onEvent(int id, const char* value) {
        std::scoped_lock lock(mMutex);
        const auto it = mBindings.find(id);
        if (it == mBindings.end()) return;
        const Binding& binding = it->second;
        const std::string text = value ? value : "";
        switch (binding.kind) {
        case Bind::Simple: mQueue.push_back({binding.action, binding.path, {}}); break;
        case Bind::Sort: mQueue.push_back({text == "Name" ? ActionKind::SortName : ActionKind::SortNewest, {}, {}}); break;
        case Bind::RenameText: mRenameText[binding.path] = text; break;
        case Bind::RenameSave: {
            const auto name = mRenameText.find(binding.path);
            if (name != mRenameText.end() && !name->second.empty()) {
                mQueue.push_back({ActionKind::Rename, binding.path, name->second});
            }
            break;
        }
        case Bind::DeleteAsk: mQueue.push_back({ActionKind::Delete, binding.path, "ask"}); break;
        }
    }

    static void thunk(int id, const char* value, void* userdata) {
        if (userdata) static_cast<Library*>(userdata)->onEvent(id, value);
    }

private:
    enum class Bind { Simple, Sort, RenameText, RenameSave, DeleteAsk };
    struct Binding {
        Bind kind{Bind::Simple};
        ActionKind action{ActionKind::Refresh};
        std::string path;
    };

    // All of these run with mMutex held.
    int bindNew(Bind kind, ActionKind action, const std::string& path) {
        const int id = mBackend->nextId();
        mBindings[id] = Binding{kind, action, path};
        mBackend->on(id, &Library::thunk, this);
        return id;
    }

    void element(int parent, const char* type, const std::string& config, int id) {
        mBackend->command("element.create",
            "{\"id\":" + std::to_string(id) + ",\"parent\":" + std::to_string(parent)
                + ",\"type\":" + quote(type) + ",\"config\":" + config + "}", true);
    }

    int button(int parent, const std::string& title, const std::string& desc, Bind kind, ActionKind action,
        const std::string& path) {
        const int id = bindNew(kind, action, path);
        std::string config = "{\"Title\":" + quote(title);
        if (!desc.empty()) config += ",\"Desc\":" + quote(desc);
        element(parent, "button", config + "}", id);
        return id;
    }

    void build(const std::vector<Row>& rows, bool sortByName) {
        Backend& b = *mBackend;
        mBackend->setOverlaySize(WidthDp, HeightDp);
        mWindow = b.nextId();
        b.command("window.create",
            "{\"id\":" + std::to_string(mWindow) + ",\"config\":{\"Title\":\"Recordings\",\"Icon\":\"wind\","
            "\"Author\":\"FlashbackBedrock\",\"Theme\":\"Dark\",\"Size\":{\"X\":" + std::to_string(WidthDp)
                + ",\"Y\":" + std::to_string(HeightDp) + "}}}", true);
        mClosedKey = -mWindow * 10 - 3;  // WindUIBE's window-destroy event id
        mBindings[mClosedKey] = Binding{Bind::Simple, ActionKind::Closed, {}};
        b.on(mClosedKey, &Library::thunk, this);

        const int tab = b.nextId();
        b.command("tab.create",
            "{\"id\":" + std::to_string(tab) + ",\"parent\":" + std::to_string(mWindow)
                + ",\"config\":{\"Title\":\"Recordings\",\"Icon\":\"layers\",\"ShowTabTitle\":true}}", true);

        const int sortId = bindNew(Bind::Sort, ActionKind::SortNewest, {});
        element(tab, "dropdown",
            std::string("{\"Title\":\"Sort by\",\"Values\":[\"Newest\",\"Name\"],\"Value\":")
                + (sortByName ? "\"Name\"" : "\"Newest\"") + "}", sortId);
        button(tab, "Refresh", "Rescan the replay folder", Bind::Simple, ActionKind::Refresh, {});
        button(tab, "Import replay", "Pick a .playback file", Bind::Simple, ActionKind::Import, {});

        if (rows.empty()) {
            const int id = b.nextId();
            element(tab, "paragraph",
                "{\"Title\":\"No recordings yet\",\"Desc\":\"Record a session, then it will show up here.\"}", id);
        }
        for (const Row& row : rows) {
            const int section = b.nextId();
            b.command("container.create",
                "{\"id\":" + std::to_string(section) + ",\"parent\":" + std::to_string(tab)
                    + ",\"type\":\"section\",\"config\":{\"Title\":" + quote(row.name) + ",\"Desc\":"
                    + quote("in " + row.world + "  |  " + row.details) + ",\"Opened\":false}}", true);
            button(section, "Play", {}, Bind::Simple, ActionKind::Play, row.path);
            button(section, "Edit camera", {}, Bind::Simple, ActionKind::Edit, row.path);
            const int renameInput = bindNew(Bind::RenameText, ActionKind::Rename, row.path);
            element(section, "input",
                "{\"Title\":\"Rename\",\"Value\":" + quote(row.name) + ",\"Placeholder\":\"New name\"}", renameInput);
            button(section, "Save name", {}, Bind::RenameSave, ActionKind::Rename, row.path);
            button(section, "Delete", {}, Bind::DeleteAsk, ActionKind::Delete, row.path);
        }
        b.command("window.action", "{\"id\":" + std::to_string(mWindow) + ",\"action\":\"open\"}", false);
        b.open();
    }

    void showDeleteDialog(const std::string& path) {
        std::scoped_lock lock(mMutex);
        if (!mBackend) return;
        Backend& b = *mBackend;
        std::string name = path;
        const auto slash = name.find_last_of('/');
        if (slash != std::string::npos) name = name.substr(slash + 1);
        const int dialog = b.nextId();
        const int cancel = b.nextId();
        const int confirm = bindNew(Bind::Simple, ActionKind::Delete, path);  // confirm button
        mDialogIds.push_back(dialog);
        mDialogIds.push_back(cancel);
        b.command("modal.create",
            "{\"id\":" + std::to_string(dialog) + ",\"type\":\"dialog\",\"config\":{\"Title\":\"Delete replay?\","
            "\"Content\":" + quote(name + "\nThis action cannot be undone.") + ",\"Icon\":\"layers\"},\"buttons\":["
            "{\"id\":" + std::to_string(cancel) + ",\"Title\":\"Cancel\",\"Variant\":\"Secondary\",\"Icon\":\"\"},"
            "{\"id\":" + std::to_string(confirm) + ",\"Title\":\"Delete replay\",\"Variant\":\"Primary\",\"Icon\":\"\"}]}",
            true);
        b.open();
        b.command("modal.action", "{\"id\":" + std::to_string(dialog) + ",\"action\":\"show\"}", false);
    }

    void tearDown(bool hideOverlay = true) {
        std::scoped_lock lock(mMutex);
        if (!mBackend) return;
        for (const auto& [id, binding] : mBindings) mBackend->off(id);
        mBindings.clear();
        mRenameText.clear();
        mDialogIds.clear();
        if (mWindow != 0) {
            mBackend->command("window.action", "{\"id\":" + std::to_string(mWindow) + ",\"action\":\"destroy\"}", false);
            if (hideOverlay) mBackend->close();
            mWindow = 0;
        }
    }

    mutable std::mutex mMutex;
    Backend* mBackend = nullptr;
    int mWindow = 0;
    int mClosedKey = 0;
    std::map<int, Binding> mBindings;
    std::map<std::string, std::string> mRenameText;
    std::vector<int> mDialogIds;
    std::deque<Action> mQueue;
};

// Real backend: WindUIBE's C ABI resolved with dlsym (WindUiLibrary.cpp).
Backend& systemBackend();

}  // namespace bedrockreplay::windui
