#pragma once
#include "abi.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace edits {
using Id = uint64_t;
using Time = int64_t;
using std::string;
using std::vector;
constexpr size_t limit = 16 * 1024 * 1024;

enum class Fault { InvalidProject, InvalidState, Stale, Busy, DiskLow };
#ifdef BLOOM_EDIT_TEST
inline int failedCheck;
inline unsigned long systemError;
inline void require(bool ok, Fault fault = Fault::InvalidProject, int line = __builtin_LINE()) {
    if (!ok) {
        failedCheck = line;
        systemError = GetLastError();
        throw fault;
    }
}
#else
inline void require(bool ok, Fault fault = Fault::InvalidProject) {
    if (!ok) throw fault;
}
#endif

struct Project {
    string id;
    Time sealedUs;
    bool camera, clicks;
    std::set<Id> audio;
};
struct Scene {
    Id id;
    Time tUs;
    string origin, kind;
    double x = 0.915625, y = 0.85, diameter = 0.22;
};
struct Focus {
    Id id;
    Time tUs;
    string origin;
    double x, y;
};
struct Gain {
    Id trackId;
    double gain = 1;
    bool muted = false;
};
struct Draft {
    Time trimIn, trimOut;
    vector<Scene> scenes;
    vector<Focus> focus;
    vector<Gain> gains;
    bool motion = true;
};
struct Document {
    Id version, revision;
    string projectId;
    Draft draft;
};

inline void validate(const Project& p, const Draft& d) {
    require(!p.id.empty() && edit_trim(d.trimIn, d.trimOut, p.sealedUs));
    require(!d.scenes.empty());
    std::set<Id> ids;
    Time prior = -1;
    for (auto& s : d.scenes) {
        require(s.id && ids.insert(s.id).second);
        require(s.origin == "live" || s.origin == "manual");
        require(s.kind == "screen" || (p.camera &&
            (s.kind == "bubble" || s.kind == "presenter" || s.kind == "split")));
        require(edit_cue(0, prior, s.tUs, p.sealedUs, s.x, s.y, s.diameter));
        prior = s.tUs;
    }
    prior = -1;
    size_t index = 0;
    for (auto& f : d.focus) {
        require(f.id && ids.insert(f.id).second);
        require(f.origin == "manual" || (p.clicks && f.origin == "click"));
        require(edit_cue(1, prior, f.tUs, p.sealedUs, f.x, f.y, 0));
        while (index + 1 < d.scenes.size() && d.scenes[index + 1].tUs <= f.tUs) ++index;
        require(d.scenes[index].kind != "presenter");
        prior = f.tUs;
    }
    auto tracks = p.audio;
    for (auto& g : d.gains) require(tracks.erase(g.trackId) && edit_gain(g.gain));
    require(tracks.empty());
}

// Closed v1 schema. The same field declarations drive both directions.
// No general JSON tree or recursive descent into unknown values.
template<class Archive, class T>
void fields(Archive& a, T& t) {
    if constexpr (std::is_same_v<std::remove_const_t<T>, Document>) {
        auto& d = t.draft;
        a.object("version", t.version, "projectId", t.projectId, "revision", t.revision,
            "trimIn", d.trimIn, "trimOut", d.trimOut, "scenes", d.scenes,
            "focus", d.focus, "gains", d.gains, "motion", d.motion);
    } else if constexpr (requires { t.kind; }) {
        a.object("id", t.id, "tUs", t.tUs, "origin", t.origin, "kind", t.kind,
            "x", t.x, "y", t.y, "diameter", t.diameter);
    } else if constexpr (requires { t.origin; }) {
        a.object("id", t.id, "tUs", t.tUs, "origin", t.origin, "x", t.x, "y", t.y);
    } else {
        a.object("trackId", t.trackId, "gain", t.gain, "muted", t.muted);
    }
}

struct Writer {
    string out;
    void value(std::string_view s) {
        require(s.size() <= limit && s.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-." ) == string::npos);
        out += '"';
        out += s;
        out += '"';
    }
    void value(bool b) { out += b ? "true" : "false"; }
    template<class N> requires std::is_arithmetic_v<N>
    void value(N n) {
        char buf[64];
        auto r = std::to_chars(buf, buf + sizeof buf, n);
        require(r.ec == std::errc{});
        out.append(buf, r.ptr);
    }
    template<class T> void value(const vector<T>& items) {
        out += '[';
        for (auto& item : items) {
            if (out.back() != '[') out += ',';
            fields(*this, item);
            require(out.size() <= limit);
        }
        out += ']';
    }
    template<class T, class... Rest>
    void pair(const char* key, const T& v, const Rest&... rest) {
        value(std::string_view(key));
        out += ':';
        value(v);
        if constexpr (sizeof...(rest)) {
            out += ',';
            pair(rest...);
        }
    }
    template<class... Args> void object(const Args&... args) {
        out += '{';
        pair(args...);
        out += '}';
    }
};

struct Reader {
    std::string_view in;
    void space() { in.remove_prefix(std::min(in.size(), in.find_first_not_of(" \t\r\n"))); }
    bool take(char c) {
        space();
        if (in.empty() || in.front() != c) return false;
        in.remove_prefix(1);
        return true;
    }
    void value(string& s) {
        require(take('"'));
        auto end = in.find('"');
        require(end != string::npos);
        s = in.substr(0, end);
        in.remove_prefix(end + 1);
        Writer{}.value(s);
    }
    void value(bool& b) {
        space();
        b = in.starts_with("true");
        require(b || in.starts_with("false"));
        in.remove_prefix(b ? 4 : 5);
    }
    template<class N> requires std::is_arithmetic_v<N>
    void value(N& n) {
        space();
        auto digits = in.substr(in.starts_with('-') ? 1 : 0);
        auto digit = [](char c) { return c >= '0' && c <= '9'; };
        require(!digits.empty() && digit(digits.front()));
        require(digits.size() < 2 || digits.front() != '0' || !digit(digits[1]));
        auto r = std::from_chars(in.data(), in.data() + in.size(), n);
        require(r.ec == std::errc{});
        auto token = in.substr(0, r.ptr - in.data());
        auto dot = token.find('.');
        require(dot == string::npos || (dot + 1 < token.size() && digit(token[dot + 1])));
        in.remove_prefix(token.size());
    }
    template<class T> void value(vector<T>& items) {
        require(take('['));
        if (take(']')) return;
        do {
            T item{};
            fields(*this, item);
            items.push_back(std::move(item));
        } while (take(','));
        require(take(']'));
    }
    template<class T, class... Rest>
    void match(const string& key, const char* name, T& v, Rest&&... rest) {
        if (key == name) value(v);
        else if constexpr (sizeof...(rest)) match(key, rest...);
        else throw Fault::InvalidProject;
    }
    template<class... Args> void object(Args&&... args) {
        require(take('{'));
        std::set<string> keys;
        do {
            string key;
            value(key);
            require(keys.insert(key).second && take(':'));
            match(key, args...);
        } while (take(','));
        require(take('}') && keys.size() == sizeof...(args) / 2);
    }
};

inline Document decode(const Project& p, std::string_view bytes) {
    require(bytes.size() <= limit);
    Reader r{bytes};
    Document doc{};
    fields(r, doc);
    r.space();
    require(r.in.empty() && doc.version == 1 && doc.revision && doc.projectId == p.id);
    validate(p, doc.draft);
    return doc;
}
inline string encode(const Document& doc) {
    Writer w;
    fields(w, doc);
    require(w.out.size() <= limit);
    return std::move(w.out);
}
}
