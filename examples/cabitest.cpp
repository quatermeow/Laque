#include <laquec.h>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#if defined(_WIN32)
#include <windows.h>
using LibHandle = HMODULE;
static LibHandle openLib(const char* p) { return LoadLibraryA(p); }
static void* symLib(LibHandle h, const char* n) { return reinterpret_cast<void*>(GetProcAddress(h, n)); }
static void closeLib(LibHandle h) { if (h) FreeLibrary(h); }
#else
#include <dlfcn.h>
using LibHandle = void*;
static LibHandle openLib(const char* p) { return dlopen(p, RTLD_NOW | RTLD_LOCAL); }
static void* symLib(LibHandle h, const char* n) { return dlsym(h, n); }
static void closeLib(LibHandle h) { if (h) dlclose(h); }
#endif

template <typename Fn>
static Fn loadFn(LibHandle h, const char* name) {
    void* p = symLib(h, name);
    assert(p != nullptr);
    return reinterpret_cast<Fn>(p);
}

int main(int argc, char** argv) {
    const char* defaultPath =
#if defined(_WIN32)
        "out/laque.dll";
#elif defined(__APPLE__)
        "out/liblaque.dylib";
#else
        "out/liblaque.so";
#endif
    const char* path = (argc > 1) ? argv[1] : defaultPath;
    LibHandle lib = openLib(path);
    if (!lib) {
        std::fprintf(stderr, "Failed to load shared library: %s\n", path);
        return 1;
    }

    auto abiVersion = loadFn<uint32_t (*)()>(lib, "lqAbiVersion");
    auto defaultStyle = loadFn<LqStyle (*)()>(lib, "lqDefaultStyle");
    auto headlessCreate = loadFn<LqHeadless* (*)(float, float, float)>(lib, "lqHeadlessCreate");
    auto headlessCtx = loadFn<LqContext* (*)(LqHeadless*)>(lib, "lqHeadlessContext");
    auto headlessDestroy = loadFn<void (*)(LqHeadless*)>(lib, "lqHeadlessDestroy");
    auto beginFrame = loadFn<void (*)(LqContext*, float, float, float, float)>(lib, "lqBeginFrame");
    auto endFrame = loadFn<void (*)(LqContext*)>(lib, "lqEndFrame");
    auto setA11y = loadFn<void (*)(LqContext*, int32_t)>(lib, "lqSetA11yEnabled");
    auto setStrict = loadFn<void (*)(LqContext*, int32_t)>(lib, "lqSetStrictIds");
    auto beginCol = loadFn<void (*)(LqContext*, const char*, const LqStyle*)>(lib, "lqBeginCol");
    auto endNode = loadFn<void (*)(LqContext*)>(lib, "lqEnd");
    auto button = loadFn<LqResponse (*)(LqContext*, const char*, int32_t)>(lib, "lqButton");
    auto dumpA11y = loadFn<size_t (*)(const LqContext*, char*, size_t)>(lib, "lqDumpA11yJson");
    auto auditUi = loadFn<size_t (*)(const LqContext*, char*, size_t)>(lib, "lqAuditUiJson");
    auto findByName = loadFn<uint64_t (*)(const LqContext*, const char*, uint8_t)>(lib, "lqFindA11yIdByName");
    auto injectHover = loadFn<void (*)(LqContext*, uint64_t)>(lib, "lqInjectHover");
    auto injectClickByName = loadFn<int32_t (*)(LqContext*, const char*, uint8_t)>(lib, "lqInjectClickByName");
    auto injectScroll = loadFn<void (*)(LqContext*, float, float, float, float)>(lib, "lqInjectScroll");
    auto injectDrag = loadFn<void (*)(LqContext*, float, float, float, float, int32_t)>(lib, "lqInjectDrag");

    assert(abiVersion() == LAQUE_C_ABI_VERSION);
    LqHeadless* h = headlessCreate(800.0f, 600.0f, 1.0f);
    assert(h != nullptr);
    LqContext* ctx = headlessCtx(h);
    assert(ctx != nullptr);
    setA11y(ctx, 1);
    setStrict(ctx, 1);

    LqStyle st = defaultStyle();
    st.growW = 1;
    st.growH = 1;
    st.padT = st.padR = st.padB = st.padL = 24.0f;
    st.gap = 12.0f;

    auto frame = [&]() -> LqResponse {
        beginFrame(ctx, 800.0f, 600.0f, 1.0f, 1.0f / 60.0f);
        beginCol(ctx, "root", &st);
        LqResponse r = button(ctx, "Save", 2);
        endNode(ctx);
        endFrame(ctx);
        return r;
    };

    frame();
    char buf[8192];
    size_t dn = dumpA11y(ctx, buf, sizeof(buf));
    assert(dn > 0 && std::strstr(buf, "\"interactableCount\":1") != nullptr);
    assert(std::strstr(buf, "\"Button\":1") != nullptr);

    size_t an = auditUi(ctx, buf, sizeof(buf));
    assert(an > 0 && std::strstr(buf, "\"score\":100") != nullptr);
    assert(std::strstr(buf, "\"issueCount\":0") != nullptr);

    uint64_t bid = findByName(ctx, "save", 3);
    assert(bid != 0);
    injectHover(ctx, bid);
    assert(injectClickByName(ctx, "SAVE", 3) == 1);
    assert(frame().clicked == 1);

    injectScroll(ctx, 100.0f, 100.0f, -3.0f, 0.0f);
    injectDrag(ctx, 10.0f, 10.0f, 120.0f, 100.0f, 4);

    headlessDestroy(h);
    closeLib(lib);
    std::printf("CABI_TEST_OK abi=%u\n", LAQUE_C_ABI_VERSION);
    return 0;
}
