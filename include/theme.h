#pragma once

#include "geom.h"

namespace laque {

struct Theme {
    Str name = "Obsidian";
    bool dark = true;

    Color bg = {};
    Color chrome = {};
    Color surfaceAlt = {};
    Color surface = {};
    Color elevated = {};
    Color glass = {};

    Color border = {};
    Color borderStrong = {};
    Color rim = {};

    Color text = {};
    Color muted = {};
    Color subtle = {};

    Color accent = {};
    Color accentHover = {};
    Color accentSoft = {};
    Color accentText = {};

    Color hoverBg = {};
    Color activeBg = {};
    Color selection = {};

    Color ok = {};
    Color warn = {};
    Color err = {};
    Color info = {};

    Color shadow = {};
    Color codeBg = {};
    Color codeLine = {};
    Color codeGutter = {};

    Color synKeyword = {};
    Color synType = {};
    Color synFunc = {};
    Color synString = {};
    Color synNumber = {};
    Color synPreproc = {};
    Color synComment = {};
    Color synPunct = {};
};

Theme obsidianDark();
Theme midnightIndigo();
Theme paperLight();
Theme slateGray();

}
