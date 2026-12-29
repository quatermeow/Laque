#pragma once

#if defined(__linux__) && !defined(__ANDROID__)

#include <dlfcn.h>
#include <stdint.h>

namespace laque::wl {

struct WlProxy;
struct WlDisplay;
struct WlRegistry;
struct WlCompositor;
struct WlSurface;
struct WlSeat;
struct WlPointer;
struct WlKeyboard;
struct WlObject;
struct XdgWmBase;
struct XdgSurface;
struct XdgToplevel;

struct WlMessage {
    const char* name;
    const char* signature;
    const struct WlInterface** types;
};

struct WlInterface {
    const char* name;
    int version;
    int methodCount;
    const WlMessage* methods;
    int eventCount;
    const WlMessage* events;
};

struct WlRegistryListener {
    void (*global)(void* data, WlRegistry* reg, uint32_t name, const char* iface, uint32_t version);
    void (*globalRemove)(void* data, WlRegistry* reg, uint32_t name);
};

struct WlSeatListener {
    void (*capabilities)(void* data, WlSeat* seat, uint32_t caps);
    void (*name)(void* data, WlSeat* seat, const char* name);
};

struct WlPointerListener {
    void (*enter)(void* data, WlPointer* ptr, uint32_t serial, WlSurface* surf, int32_t sx, int32_t sy);
    void (*leave)(void* data, WlPointer* ptr, uint32_t serial, WlSurface* surf);
    void (*motion)(void* data, WlPointer* ptr, uint32_t time, int32_t sx, int32_t sy);
    void (*button)(void* data, WlPointer* ptr, uint32_t serial, uint32_t time, uint32_t button, uint32_t state);
    void (*axis)(void* data, WlPointer* ptr, uint32_t time, uint32_t axis, int32_t value);
    void (*frame)(void* data, WlPointer* ptr);
    void (*axisSource)(void* data, WlPointer* ptr, uint32_t source);
    void (*axisStop)(void* data, WlPointer* ptr, uint32_t time, uint32_t axis);
    void (*axisDiscrete)(void* data, WlPointer* ptr, uint32_t axis, int32_t discrete);
};

struct WlKeyboardListener {
    void (*keymap)(void* data, WlKeyboard* kb, uint32_t format, int32_t fd, uint32_t size);
    void (*enter)(void* data, WlKeyboard* kb, uint32_t serial, WlSurface* surf, void* keys);
    void (*leave)(void* data, WlKeyboard* kb, uint32_t serial, WlSurface* surf);
    void (*key)(void* data, WlKeyboard* kb, uint32_t serial, uint32_t time, uint32_t key, uint32_t state);
    void (*modifiers)(void* data, WlKeyboard* kb, uint32_t serial, uint32_t dep, uint32_t lat, uint32_t lock, uint32_t grp);
    void (*repeatInfo)(void* data, WlKeyboard* kb, int32_t rate, int32_t delay);
};

struct XdgWmBaseListener {
    void (*ping)(void* data, XdgWmBase* base, uint32_t serial);
};

struct XdgSurfaceListener {
    void (*configure)(void* data, XdgSurface* surf, uint32_t serial);
};

struct XdgToplevelListener {
    void (*configure)(void* data, XdgToplevel* tl, int32_t w, int32_t h, void* states);
    void (*close)(void* data, XdgToplevel* tl);
};

constexpr uint32_t kSeatCapPointer = 1u;
constexpr uint32_t kSeatCapKeyboard = 2u;
constexpr uint32_t kMarshalDestroy = 1u;

struct WlApi {
    void* lib = nullptr;
    WlDisplay* (*connect)(const char*) = nullptr;
    void (*disconnect)(WlDisplay*) = nullptr;
    int (*getFd)(WlDisplay*) = nullptr;
    int (*dispatch)(WlDisplay*) = nullptr;
    int (*dispatchPending)(WlDisplay*) = nullptr;
    int (*roundtrip)(WlDisplay*) = nullptr;
    int (*flush)(WlDisplay*) = nullptr;
    int (*prepareRead)(WlDisplay*) = nullptr;
    int (*readEvents)(WlDisplay*) = nullptr;
    void (*cancelRead)(WlDisplay*) = nullptr;
    int (*addListener)(WlProxy*, void (**)(void), void*) = nullptr;
    WlProxy* (*marshalConstructor)(WlProxy*, uint32_t opcode, const WlInterface* iface, ...) = nullptr;
    WlProxy* (*marshalConstructorVersioned)(WlProxy*, uint32_t opcode, const WlInterface* iface, uint32_t version, ...) = nullptr;
    void (*marshal)(WlProxy*, uint32_t opcode, ...) = nullptr;
    void (*proxyDestroy)(WlProxy*) = nullptr;

    const WlInterface* registryIface = nullptr;
    const WlInterface* compositorIface = nullptr;
    const WlInterface* surfaceIface = nullptr;
    const WlInterface* seatIface = nullptr;
    const WlInterface* pointerIface = nullptr;
    const WlInterface* keyboardIface = nullptr;
    const WlInterface* shmIface = nullptr;
    const WlInterface* dataDeviceMgrIface = nullptr;
    const WlInterface* dataDeviceIface = nullptr;
    const WlInterface* dataSourceIface = nullptr;

    bool init() {
        lib = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_LOCAL);
        if (!lib) return false;
        auto load = [&](auto& fn, const char* sym) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(dlsym(lib, sym));
            return fn != nullptr;
        };
        bool ok = load(connect, "wl_display_connect") &&
                  load(disconnect, "wl_display_disconnect") &&
                  load(getFd, "wl_display_get_fd") &&
                  load(dispatch, "wl_display_dispatch") &&
                  load(dispatchPending, "wl_display_dispatch_pending") &&
                  load(roundtrip, "wl_display_roundtrip") &&
                  load(flush, "wl_display_flush") &&
                  load(addListener, "wl_proxy_add_listener") &&
                  load(marshalConstructor, "wl_proxy_marshal_constructor") &&
                  load(marshalConstructorVersioned, "wl_proxy_marshal_constructor_versioned") &&
                  load(marshal, "wl_proxy_marshal") &&
                  load(proxyDestroy, "wl_proxy_destroy");
        load(prepareRead, "wl_display_prepare_read");
        load(readEvents, "wl_display_read_events");
        load(cancelRead, "wl_display_cancel_read");
        registryIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_registry_interface"));
        compositorIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_compositor_interface"));
        surfaceIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_surface_interface"));
        seatIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_seat_interface"));
        pointerIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_pointer_interface"));
        keyboardIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_keyboard_interface"));
        shmIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_shm_interface"));
        dataDeviceMgrIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_data_device_manager_interface"));
        dataDeviceIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_data_device_interface"));
        dataSourceIface = reinterpret_cast<const WlInterface*>(dlsym(lib, "wl_data_source_interface"));
        if (!ok || !registryIface || !compositorIface || !surfaceIface || !seatIface || !pointerIface || !keyboardIface) {
            shutdown();
            return false;
        }
        return true;
    }

    void shutdown() {
        if (lib) { dlclose(lib); lib = nullptr; }
    }
};

inline const WlInterface* xdgSurfaceIfaceRef();
inline const WlInterface* xdgToplevelIfaceRef();

inline const WlInterface& xdgToplevelIface() {
    static const WlInterface* kNoTypes[] = { nullptr, nullptr, nullptr };
    static const WlMessage kMethods[] = {
        { "destroy", "", kNoTypes },
        { "set_parent", "?o", kNoTypes },
        { "set_title", "s", kNoTypes },
        { "set_app_id", "s", kNoTypes },
        { "show_window_menu", "ouii", kNoTypes },
        { "move", "ou", kNoTypes },
        { "resize", "ouu", kNoTypes },
        { "set_max_size", "ii", kNoTypes },
        { "set_min_size", "ii", kNoTypes },
        { "set_maximized", "", kNoTypes },
        { "unset_maximized", "", kNoTypes },
        { "set_fullscreen", "?o", kNoTypes },
        { "unset_fullscreen", "", kNoTypes },
        { "set_minimized", "", kNoTypes },
    };
    static const WlMessage kEvents[] = {
        { "configure", "iia", kNoTypes },
        { "close", "", kNoTypes },
    };
    static const WlInterface kIface = { "xdg_toplevel", 1, 14, kMethods, 2, kEvents };
    return kIface;
}

inline const WlInterface& xdgSurfaceIface() {
    static const WlInterface* kGetTopTypes[] = { xdgToplevelIfaceRef() };
    static const WlInterface* kNoTypes[] = { nullptr, nullptr, nullptr, nullptr };
    static const WlMessage kMethods[] = {
        { "destroy", "", kNoTypes },
        { "get_toplevel", "n", kGetTopTypes },
        { "get_popup", "n?oo", kNoTypes },
        { "set_window_geometry", "iiii", kNoTypes },
        { "ack_configure", "u", kNoTypes },
    };
    static const WlMessage kEvents[] = {
        { "configure", "u", kNoTypes },
    };
    static const WlInterface kIface = { "xdg_surface", 1, 5, kMethods, 1, kEvents };
    return kIface;
}

inline const WlInterface& xdgWmBaseIface(const WlInterface* wlSurface) {
    static const WlInterface* kGetSurfTypes[2] = { nullptr, nullptr };
    kGetSurfTypes[0] = xdgSurfaceIfaceRef();
    kGetSurfTypes[1] = wlSurface;
    static const WlInterface* kNoTypes[] = { nullptr, nullptr };
    static const WlMessage kMethods[] = {
        { "destroy", "", kNoTypes },
        { "create_positioner", "n", kNoTypes },
        { "get_xdg_surface", "no", kGetSurfTypes },
        { "pong", "u", kNoTypes },
    };
    static const WlMessage kEvents[] = {
        { "ping", "u", kNoTypes },
    };
    static const WlInterface kIface = { "xdg_wm_base", 1, 4, kMethods, 1, kEvents };
    return kIface;
}

inline const WlInterface* xdgSurfaceIfaceRef() { return &xdgSurfaceIface(); }
inline const WlInterface* xdgToplevelIfaceRef() { return &xdgToplevelIface(); }

}

#endif
