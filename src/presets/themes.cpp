#include <theme.h>

namespace laque {

Theme obsidianDark() {
    Theme t{};
    t.name = "Obsidian";
    t.dark = true;

    t.bg = Color::hex(0x0C0C0E);
    t.chrome = Color::hex(0x111114);
    t.surfaceAlt = Color::hex(0x141418);
    t.surface = Color::hex(0x19191E);
    t.elevated = Color::hex(0x23232A);
    t.glass = Color::rgba(20, 20, 25, 224);

    t.border = Color::rgba(116, 116, 128, 22);
    t.borderStrong = Color::rgba(150, 150, 165, 32);
    t.rim = Color::rgba(165, 165, 180, 14);

    t.text = Color::hex(0xECECEF);
    t.muted = Color::hex(0x9898A4);
    t.subtle = Color::hex(0x646470);

    t.accent = Color::hex(0xE8E9EE);
    t.accentHover = Color::hex(0xFFFFFF);
    t.accentSoft = Color::rgba(160, 162, 176, 14);
    t.accentText = Color::hex(0x111114);

    t.hoverBg = Color::rgba(125, 125, 140, 12);
    t.activeBg = Color::rgba(148, 148, 164, 18);
    t.selection = Color::rgba(150, 165, 210, 32);

    t.ok = Color::hex(0x4ADE80);
    t.warn = Color::hex(0xF5B942);
    t.err = Color::hex(0xF87171);
    t.info = Color::hex(0x60A5FA);

    t.shadow = Color::rgba(0, 0, 0, 178);
    t.codeBg = Color::hex(0x0D0D10);
    t.codeLine = Color::rgba(110, 110, 122, 7);
    t.codeGutter = Color::hex(0x52525C);

    t.synKeyword = Color::hex(0xF48FB1);
    t.synType = Color::hex(0x88C8F7);
    t.synFunc = Color::hex(0xE2E8F0);
    t.synString = Color::hex(0x96DFAC);
    t.synNumber = Color::hex(0xF7C97E);
    t.synPreproc = Color::hex(0xB794F4);
    t.synComment = Color::hex(0x5F5F6B);
    t.synPunct = Color::hex(0x8C8C98);
    return t;
}

Theme midnightIndigo() {
    Theme t{};
    t.name = "Indigo";
    t.dark = true;

    t.bg = Color::hex(0x0B0F14);
    t.chrome = Color::hex(0x0F141B);
    t.surfaceAlt = Color::hex(0x131922);
    t.surface = Color::hex(0x18202B);
    t.elevated = Color::hex(0x212B3A);
    t.glass = Color::rgba(18, 24, 33, 224);

    t.border = Color::rgba(120, 140, 168, 22);
    t.borderStrong = Color::rgba(150, 174, 206, 32);
    t.rim = Color::rgba(168, 192, 222, 14);

    t.text = Color::hex(0xE6ECF4);
    t.muted = Color::hex(0x8E9FB4);
    t.subtle = Color::hex(0x58697E);

    t.accent = Color::hex(0x689CE8);
    t.accentHover = Color::hex(0x82B0F5);
    t.accentSoft = Color::rgba(104, 156, 232, 24);
    t.accentText = Color::hex(0x0B111A);

    t.hoverBg = Color::rgba(120, 142, 170, 12);
    t.activeBg = Color::rgba(140, 165, 198, 18);
    t.selection = Color::rgba(104, 156, 232, 42);

    t.ok = Color::hex(0x4FC597);
    t.warn = Color::hex(0xE6B55C);
    t.err = Color::hex(0xE66E72);
    t.info = Color::hex(0x68BBE3);

    t.shadow = Color::rgba(4, 8, 14, 180);
    t.codeBg = Color::hex(0x0D1117);
    t.codeLine = Color::rgba(115, 138, 168, 7);
    t.codeGutter = Color::hex(0x4B5A6D);

    t.synKeyword = Color::hex(0xE093C6);
    t.synType = Color::hex(0x7AC7E8);
    t.synFunc = Color::hex(0x95B8F0);
    t.synString = Color::hex(0x99D6A8);
    t.synNumber = Color::hex(0xF0C284);
    t.synPreproc = Color::hex(0xB4A4F0);
    t.synComment = Color::hex(0x56677B);
    t.synPunct = Color::hex(0x8697AC);
    return t;
}

Theme paperLight() {
    Theme t{};
    t.name = "Paper";
    t.dark = false;

    t.bg = Color::hex(0xF3F3F0);
    t.chrome = Color::hex(0xEBEBE7);
    t.surfaceAlt = Color::hex(0xEEEEEA);
    t.surface = Color::hex(0xFFFFFF);
    t.elevated = Color::hex(0xFFFFFF);
    t.glass = Color::rgba(255, 255, 255, 236);

    t.border = Color::rgba(18, 18, 20, 22);
    t.borderStrong = Color::rgba(18, 18, 20, 42);
    t.rim = Color::rgba(255, 255, 255, 210);

    t.text = Color::hex(0x141416);
    t.muted = Color::hex(0x5B5B63);
    t.subtle = Color::hex(0x8B8B94);

    t.accent = Color::hex(0x18181B);
    t.accentHover = Color::hex(0x2B2B31);
    t.accentSoft = Color::rgba(20, 20, 24, 14);
    t.accentText = Color::hex(0xFFFFFF);

    t.hoverBg = Color::rgba(18, 18, 20, 12);
    t.activeBg = Color::rgba(18, 18, 20, 20);
    t.selection = Color::rgba(24, 24, 28, 28);

    t.ok = Color::hex(0x15803D);
    t.warn = Color::hex(0xB45309);
    t.err = Color::hex(0xB91C1C);
    t.info = Color::hex(0x0369A1);

    t.shadow = Color::rgba(15, 15, 18, 34);
    t.codeBg = Color::hex(0xFAFAF8);
    t.codeLine = Color::rgba(18, 18, 20, 8);
    t.codeGutter = Color::hex(0x9A9AA2);

    t.synKeyword = Color::hex(0x7C2D8E);
    t.synType = Color::hex(0x0F5F8F);
    t.synFunc = Color::hex(0x1F2937);
    t.synString = Color::hex(0x166534);
    t.synNumber = Color::hex(0x9A3412);
    t.synPreproc = Color::hex(0x9D174D);
    t.synComment = Color::hex(0x8A8A92);
    t.synPunct = Color::hex(0x63636B);
    return t;
}

Theme slateGray() {
    Theme t{};
    t.name = "Slate";
    t.dark = true;

    t.bg = Color::hex(0x0F0F0F);
    t.chrome = Color::hex(0x131313);
    t.surfaceAlt = Color::hex(0x161616);
    t.surface = Color::hex(0x1C1C1C);
    t.elevated = Color::hex(0x262626);
    t.glass = Color::rgba(22, 22, 22, 226);

    t.border = Color::rgba(116, 116, 116, 20);
    t.borderStrong = Color::rgba(150, 150, 150, 30);
    t.rim = Color::rgba(165, 165, 165, 12);

    t.text = Color::hex(0xEBEBEB);
    t.muted = Color::hex(0x969696);
    t.subtle = Color::hex(0x616161);

    t.accent = Color::hex(0xE2E2E2);
    t.accentHover = Color::hex(0xFFFFFF);
    t.accentSoft = Color::rgba(160, 160, 160, 14);
    t.accentText = Color::hex(0x101010);

    t.hoverBg = Color::rgba(122, 122, 122, 12);
    t.activeBg = Color::rgba(148, 148, 148, 18);
    t.selection = Color::rgba(160, 160, 160, 26);

    t.ok = Color::hex(0xC4C4C4);
    t.warn = Color::hex(0xA8A8A8);
    t.err = Color::hex(0xD4D4D4);
    t.info = Color::hex(0xB8B8B8);

    t.shadow = Color::rgba(0, 0, 0, 180);
    t.codeBg = Color::hex(0x111111);
    t.codeLine = Color::rgba(110, 110, 110, 7);
    t.codeGutter = Color::hex(0x4F4F4F);

    t.synKeyword = Color::hex(0xE6E6E6);
    t.synType = Color::hex(0xC6C6C6);
    t.synFunc = Color::hex(0xDCDCDC);
    t.synString = Color::hex(0xADADAD);
    t.synNumber = Color::hex(0xCCCCCC);
    t.synPreproc = Color::hex(0x9E9E9E);
    t.synComment = Color::hex(0x5E5E5E);
    t.synPunct = Color::hex(0x7A7A7A);
    return t;
}

}
