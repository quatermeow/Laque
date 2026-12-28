#include "ui/internal.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace laque {

void StateStore::clear() {
    m_entries.clear();
}

bool StateStore::has(Str key) const {
    for (const StateEntry& e : m_entries) {
        if (e.key == key) return true;
    }
    return false;
}

void StateStore::erase(Str key) {
    for (size_t i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].key == key) {
            m_entries.erase(m_entries.begin() + static_cast<ptrdiff_t>(i));
            return;
        }
    }
}

void StateStore::setStr(Str key, Str value) {
    for (StateEntry& e : m_entries) {
        if (e.key == key) {
            e.value.assign(value.data(), value.size());
            return;
        }
    }
    m_entries.push_back({ std::string(key), std::string(value) });
}

Str StateStore::getStr(Str key, Str fallback) const {
    for (const StateEntry& e : m_entries) {
        if (e.key == key) return e.value;
    }
    return fallback;
}

void StateStore::setInt(Str key, i32 value) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", value);
    setStr(key, buf);
}

i32 StateStore::getInt(Str key, i32 fallback) const {
    Str s = getStr(key, {});
    if (s.empty()) return fallback;
    std::string tmp(s);
    return static_cast<i32>(std::strtol(tmp.c_str(), nullptr, 10));
}

void StateStore::setFloat(Str key, f32 value) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.6g", value);
    setStr(key, buf);
}

f32 StateStore::getFloat(Str key, f32 fallback) const {
    Str s = getStr(key, {});
    if (s.empty()) return fallback;
    std::string tmp(s);
    return std::strtof(tmp.c_str(), nullptr);
}

void StateStore::setBool(Str key, bool value) {
    setStr(key, value ? "1" : "0");
}

bool StateStore::getBool(Str key, bool fallback) const {
    Str s = getStr(key, {});
    if (s.empty()) return fallback;
    return s == "1" || s == "true" || s == "TRUE";
}

void StateStore::setRect(Str key, Rect value) {
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%.4f %.4f %.4f %.4f", value.x, value.y, value.w, value.h);
    setStr(key, buf);
}

Rect StateStore::getRect(Str key, Rect fallback) const {
    Str s = getStr(key, {});
    if (s.empty()) return fallback;
    std::istringstream iss((std::string(s)));
    Rect out = fallback;
    if (iss >> out.x >> out.y >> out.w >> out.h) return out;
    return fallback;
}

std::string StateStore::saveToString() const {
    std::string out;
    out += "[LaqueState]\n";
    for (const StateEntry& e : m_entries) {
        out += e.key;
        out += '=';
        for (char ch : e.value) {
            if (ch == '\\') out += "\\\\";
            else if (ch == '\n') out += "\\n";
            else if (ch == '\r') out += "\\r";
            else out += ch;
        }
        out += '\n';
    }
    return out;
}

bool StateStore::loadFromString(Str data) {
    std::istringstream iss((std::string(data)));
    std::string line;
    bool loadedAny = false;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '[' || line[0] == '#' || line[0] == ';') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        std::string key = line.substr(0, eq);
        std::string raw = line.substr(eq + 1);
        std::string val;
        val.reserve(raw.size());
        for (size_t i = 0; i < raw.size(); ++i) {
            if (raw[i] == '\\' && i + 1 < raw.size()) {
                char nx = raw[++i];
                if (nx == 'n') val += '\n';
                else if (nx == 'r') val += '\r';
                else val += nx;
            } else {
                val += raw[i];
            }
        }
        setStr(key, val);
        loadedAny = true;
    }
    return loadedAny || data.find("[LaqueState]") != std::string_view::npos;
}

bool StateStore::saveToFile(Str path) const {
    std::ofstream ofs((std::string(path)), std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    std::string s = saveToString();
    ofs.write(s.data(), static_cast<std::streamsize>(s.size()));
    return ofs.good();
}

bool StateStore::loadFromFile(Str path) {
    std::ifstream ifs((std::string(path)), std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return loadFromString(oss.str());
}

StateStore& Context::stateStore() {
    return m_impl->stateStore;
}

const StateStore& Context::stateStore() const {
    return m_impl->stateStore;
}

void Context::setEventLogEnabled(bool enabled) {
    m_impl->eventLogOn = enabled;
}

bool Context::eventLogEnabled() const {
    return m_impl->eventLogOn;
}

void Context::logEvent(Str text) {
    ContextImpl& c = *m_impl;
    if (c.uiEventLog.size() >= 128) c.uiEventLog.pop_front();
    c.uiEventLog.emplace_back(text.data(), text.size());
}

u32 Context::eventLogCount() const {
    return static_cast<u32>(m_impl->uiEventLog.size());
}

Str Context::eventLogItem(u32 idx) const {
    if (idx >= m_impl->uiEventLog.size()) return {};
    return m_impl->uiEventLog[idx];
}

void Context::clearEventLog() {
    m_impl->uiEventLog.clear();
}

}
