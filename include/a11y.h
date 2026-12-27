#pragma once

#include "geom.h"
#include "types.h"

namespace laque {

enum class A11yRole : u8 {
    None = 0,
    Window,
    Group,
    Button,
    CheckBox,
    Toggle,
    Slider,
    Text,
    TextInput,
    List,
    ListItem,
    Tab,
    Menu,
    MenuItem,
    ComboBox,
    ScrollArea,
    ProgressBar,
    Dialog,
};

struct A11yNode {
    Id id = kNoId;
    Id parent = kNoId;
    Rect rect = {};
    A11yRole role = A11yRole::None;
    Str name = {};
    Str value = {};
    bool focused = false;
    bool checked = false;
    bool hasChecked = false;
    bool disabled = false;
};

inline Str a11yRoleName(A11yRole role) {
    switch (role) {
    case A11yRole::None: return "None";
    case A11yRole::Window: return "Window";
    case A11yRole::Group: return "Group";
    case A11yRole::Button: return "Button";
    case A11yRole::CheckBox: return "CheckBox";
    case A11yRole::Toggle: return "Toggle";
    case A11yRole::Slider: return "Slider";
    case A11yRole::Text: return "Text";
    case A11yRole::TextInput: return "TextInput";
    case A11yRole::List: return "List";
    case A11yRole::ListItem: return "ListItem";
    case A11yRole::Tab: return "Tab";
    case A11yRole::Menu: return "Menu";
    case A11yRole::MenuItem: return "MenuItem";
    case A11yRole::ComboBox: return "ComboBox";
    case A11yRole::ScrollArea: return "ScrollArea";
    case A11yRole::ProgressBar: return "ProgressBar";
    case A11yRole::Dialog: return "Dialog";
    }
    return "None";
}

}
