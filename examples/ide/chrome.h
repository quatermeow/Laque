#pragma once

#include <laque.h>
#include <string>
#include <vector>

namespace ide {

struct IdeFile {
    std::string name;
    std::string path;
    std::string folder;
    laque::Icon icon = laque::Icon::FileCode;
    laque::Color iconTint = laque::Color::transparent();
    std::string gitStatus;
    int added = 0;
    int removed = 0;
    bool isCpp = true;
    laque::EditorState editor;
};

struct ProblemItem {
    int fileIdx = 0;
    int line = 0;
    std::string severity;
    std::string message;
    std::string code;
};

struct TermLine {
    std::string text;
    laque::Color color;
    bool isPrompt = false;
};

struct ToastMsg {
    std::string title;
    std::string detail;
    laque::Icon icon = laque::Icon::Check;
    laque::Color accent = laque::Color::transparent();
    float timer = 0.0f;
    float duration = 2.8f;
};

enum class SideTab : int {
    Explorer = 0,
    Search = 1,
    Git = 2,
    Run = 3,
    Extensions = 4,
    Settings = 5,
};

enum class BottomTab : int {
    Terminal = 0,
    Problems = 1,
    Output = 2,
    Metrics = 3,
};

struct IdeState {
    std::vector<IdeFile> files;
    std::vector<int> openTabs;
    int activeTab = 0;
    int splitFile = 1;
    bool splitOpen = false;

    SideTab sideTab = SideTab::Explorer;
    BottomTab bottomTab = BottomTab::Terminal;
    bool sidebarOpen = true;
    bool bottomOpen = true;
    bool showMinimap = true;
    bool showGutter = true;
    bool enableGlass = true;
    bool vsync = true;

    float sidebarWidth = 248.0f;
    float bottomHeight = 186.0f;
    float splitWidth = 460.0f;

    int themeIdx = 0;
    bool dirOpen[6] = { true, true, true, true, true, true };
    std::string searchQuery;
    std::string commitMsg;

    bool paletteOpen = false;
    std::string paletteQuery;
    int paletteIndex = 0;

    std::vector<ProblemItem> problems;
    std::vector<TermLine> terminal;
    std::string termInput;
    std::vector<std::string> buildLog;

    ToastMsg toast{};
    int scratchCount = 1;
    bool requestQuit = false;
    bool requestMin = false;
    bool requestMax = false;
    bool isMaximized = false;

    void init();
    void applyTheme(laque::Context& ui, int idx);
    void openFile(int fileIdx);
    void closeTab(int tabPos);
    void showToast(const std::string& title, const std::string& detail, laque::Icon ic, laque::Color col);
    void runTermCmd(laque::Context& ui, const std::string& cmd);
    IdeFile* activeFile();
};

void syntaxCpp(laque::Str line, int lineIdx, const laque::Theme& t, std::vector<laque::SyntaxSpan>& out);

void drawTitlebar(laque::Context& ui, IdeState& st);
void drawActivityAndSidebar(laque::Context& ui, IdeState& st);
void drawEditorArea(laque::Context& ui, IdeState& st);
void drawBottomPanel(laque::Context& ui, IdeState& st);
void drawStatusBar(laque::Context& ui, IdeState& st);
void drawPalette(laque::Context& ui, IdeState& st);

}
