#pragma once
#include <charconv>
#include <cmath>
#include <string>
#include <map>
#include <vector>
#include <algorithm>

namespace bloom::recover {
using std::string;
using std::vector;
using Tick = long long;
enum class Reason { Complete, Marker, Missing, Size, Media, Event, Torn, Sequence,
                    Invalid, Limit, Version, Unsafe, Busy, IO, NoPrefix };
inline void need(bool ok, Reason why = Reason::Invalid) {
    if (!ok) throw why;
}

// All v1 strings are ASCII literals, GUIDs or UTC timestamps. Reject escapes,
// unknown types and oversized structures before handing anything to peers.
struct Value {
    char type{};
    string token;
    std::map<string, Value> fields;
    vector<Value> items;
    const Value& operator[](const string& name) const {
        auto it = fields.find(name);
        need(it != fields.end());
        return it->second;
    }
    void object(size_t n) const { need(type == '{' && fields.size() == n); }
    const auto& list() const { need(type == '['); return items; }
    string str() const { need(type == '"'); return token; }
    bool flag() const { need(type == 'b'); return token == "true"; }
    template<class T> T number() const {
        need(type == 'n');
        T v{};
        auto end = token.data() + token.size();
        auto r = std::from_chars(token.data(), end, v);
        need(r.ec == std::errc{} && r.ptr == end && std::isfinite(v));
        return v;
    }
    Tick integer() const { return number<Tick>(); }
    void version() const {
        if (fields.contains("version")) need((*this)["version"].integer() == 1, Reason::Version);
    }
};

class Parser {
    const string& s;
    size_t pos{}, nodes{};
    char peek() const { return pos < s.size() ? s[pos] : 0; }
    void space() { while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n') ++pos; }
    bool eat(char c) {
        if (peek() != c) return false;
        ++pos;
        return true;
    }
    string quoted() {
        need(eat('"'));
        size_t start = pos;
        while (!eat('"')) {
            need(peek() >= 32 && peek() < 127 && peek() != '\\');
            ++pos;
        }
        return s.substr(start, pos-start-1);
    }
    bool digit() const { return peek() >= '0' && peek() <= '9'; }
    void digits() { need(digit()); while (digit()) ++pos; }
    Value parse(int depth) {
        space();
        need(++nodes <= 1200000, Reason::Limit);
        Value v;
        v.type = peek();
        if (eat('{') || eat('[')) {
            need(depth <= 16, Reason::Limit);
            char end = v.type == '{' ? '}' : ']';
            space();
            if (!eat(end)) {
                do {
                    space();
                    if (end == '}') {
                        auto key = quoted();
                        space();
                        need(eat(':'));
                        need(v.fields.emplace(key, parse(depth+1)).second);
                    } else v.items.push_back(parse(depth+1));
                    space();
                } while (eat(','));
                need(eat(end));
            }
        } else if (peek() == '"') v.token = quoted();
        else if (peek() == 't' || peek() == 'f') {
            v.type = 'b';
            v.token = peek() == 't' ? "true" : "false";
            need(s.compare(pos, v.token.size(), v.token) == 0);
            pos += v.token.size();
        } else {
            size_t start = pos;
            eat('-');
            if (!eat('0')) digits();
            if (eat('.')) digits();
            if (eat('e') || eat('E')) {
                if (!eat('+')) eat('-');
                digits();
            }
            v.type = 'n';
            v.token = s.substr(start, pos-start);
            v.number<double>();
        }
        return v;
    }
public:
    explicit Parser(const string& bytes) : s(bytes) {}
    Value read() {
        auto v = parse(1);
        space();
        need(pos == s.size());
        v.version();
        return v;
    }
};
}
