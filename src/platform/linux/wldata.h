#pragma once

#if defined(__linux__) && !defined(__ANDROID__)

#include "platform/linux/wlabi.h"

namespace laque::wl {

struct WlShm;
struct WlBuffer;
struct WlDataDeviceManager;
struct WlDataDevice;
struct WlDataSource;
struct WlDataOffer;

struct WlCursorImage {
    uint32_t width;
    uint32_t height;
    uint32_t hotspotX;
    uint32_t hotspotY;
    uint32_t delay;
};

struct WlCursor {
    unsigned int imageCount;
    WlCursorImage** images;
    char* name;
};

struct WlCursorTheme;

struct WlDataSourceListener {
    void (*target)(void* data, WlDataSource* src, const char* mimeType);
    void (*send)(void* data, WlDataSource* src, const char* mimeType, int32_t fd);
    void (*cancelled)(void* data, WlDataSource* src);
};

struct WlDataOfferListener {
    void (*offer)(void* data, WlDataOffer* offer, const char* mimeType);
};

struct WlDataDeviceListener {
    void (*dataOffer)(void* data, WlDataDevice* dev, WlDataOffer* id);
    void (*enter)(void* data, WlDataDevice* dev, uint32_t serial, WlSurface* surf, int32_t x, int32_t y, WlDataOffer* id);
    void (*leave)(void* data, WlDataDevice* dev);
    void (*motion)(void* data, WlDataDevice* dev, uint32_t time, int32_t x, int32_t y);
    void (*drop)(void* data, WlDataDevice* dev);
    void (*selection)(void* data, WlDataDevice* dev, WlDataOffer* id);
};

struct WlCursorApi {
    void* lib = nullptr;
    WlCursorTheme* (*themeLoad)(const char* name, int size, WlShm* shm) = nullptr;
    void (*themeDestroy)(WlCursorTheme* theme) = nullptr;
    WlCursor* (*themeGetCursor)(WlCursorTheme* theme, const char* name) = nullptr;
    WlBuffer* (*imageGetBuffer)(WlCursorImage* img) = nullptr;

    bool init() {
        lib = dlopen("libwayland-cursor.so.0", RTLD_NOW | RTLD_LOCAL);
        if (!lib) return false;
        themeLoad = reinterpret_cast<decltype(themeLoad)>(dlsym(lib, "wl_cursor_theme_load"));
        themeDestroy = reinterpret_cast<decltype(themeDestroy)>(dlsym(lib, "wl_cursor_theme_destroy"));
        themeGetCursor = reinterpret_cast<decltype(themeGetCursor)>(dlsym(lib, "wl_cursor_theme_get_cursor"));
        imageGetBuffer = reinterpret_cast<decltype(imageGetBuffer)>(dlsym(lib, "wl_cursor_image_get_buffer"));
        if (!themeLoad || !themeDestroy || !themeGetCursor || !imageGetBuffer) {
            shutdown();
            return false;
        }
        return true;
    }

    void shutdown() {
        if (lib) { dlclose(lib); lib = nullptr; }
    }
};

}

#endif
