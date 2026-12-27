#pragma once

#include "geom.h"
#include "types.h"
#include <string>
#include <vector>

namespace laque {

struct StateEntry {
    std::string key;
    std::string value;
};

class StateStore {
public:
    void clear();
    bool has(Str key) const;
    void erase(Str key);

    void setStr(Str key, Str value);
    Str getStr(Str key, Str fallback = {}) const;

    void setInt(Str key, i32 value);
    i32 getInt(Str key, i32 fallback = 0) const;

    void setFloat(Str key, f32 value);
    f32 getFloat(Str key, f32 fallback = 0.0f) const;

    void setBool(Str key, bool value);
    bool getBool(Str key, bool fallback = false) const;

    void setRect(Str key, Rect value);
    Rect getRect(Str key, Rect fallback = {}) const;

    std::string saveToString() const;
    bool loadFromString(Str data);
    bool saveToFile(Str path) const;
    bool loadFromFile(Str path);

    const std::vector<StateEntry>& entries() const { return m_entries; }

private:
    std::vector<StateEntry> m_entries;
};

}
