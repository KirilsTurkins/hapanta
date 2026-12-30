#pragma once
#include <dlfcn.h>

// Linux window grants open the system X11 and Xft interfaces on demand.
// Keep the small set of public ABI types here so installing a display SDK
// is unnecessary for building the compiler or running a headless program.
namespace hap::rt::lib::ui::display::x11 {
using Id = unsigned long;
struct Display;
struct Visual;
struct GC;
struct Text;
struct Image;
struct Method;
struct Context;
struct Rectangle {
    short x, y;
    unsigned short w, h;
};
struct Extents {
    unsigned short w, h;
    short x, y, advance, rise;
};
struct Font {
    int ascent, descent, height, maximum;
    void* charset;
    void* pattern;
};
struct Ink {
    Id pixel;
    unsigned short red, green, blue, alpha;
};
struct Hints {
    long flags;
    int x, y, width, height, min_width, min_height, max_width, max_height;
    int step_width, step_height, min_x, min_y, max_x, max_y, base_width, base_height, gravity;
};
struct Header {
    int type;
    Id serial;
    int sent;
    Display* display;
    Id window;
};
struct Key {
    Header header;
    Id root, child, time;
    int x, y, screen_x, screen_y;
    unsigned state, code;
    int same;
};
union Event {
    Header header;
    Key key;
    struct {
        Header header;
        Id window;
        int x, y, width, height, border;
        Id above;
        int override_redirect;
    } configure;
    struct {
        Header header;
        Id protocol;
        int format;
        long values[5];
    } message;
    struct {
        Header header;
        Id requestor, selection, target, property, time;
    } request;
    struct {
        Header header;
        Id selection, target, property, time;
    } notify;
    struct {
        Header header;
        Id atom, time;
        int state;
    } property;
    long padding[24];
};
static_assert(sizeof(Event) == 192 && sizeof(Key) == 96 && sizeof(Hints) == 80);
enum : int {
    key_down = 2,
    button_down = 4,
    button_up = 5,
    motion = 6,
    focus_in = 9,
    focus_out = 10,
    expose = 12,
    configure = 22,
    client = 33,
    property = 28,
    selection_clear = 29,
    selection_request = 30,
    selection_notify = 31,
    shift = 1,
    ctrl = 4,
    alt = 8,
    held = 256,
    input_mask = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 6) | (1 << 15) | (1 << 17) | (1 << 21),
    minimum_size = 1 << 4,
    position = 1 << 2
};
struct System {
    void* lib = dlopen("libX11.so.6", RTLD_LOCAL | RTLD_NOW);
    void* ft = lib ? dlopen("libXft.so.2", RTLD_LOCAL | RTLD_NOW) : nullptr;
    bool ok = lib && ft;
    template <class T> T get(void* library, const char* name) {
        auto address = library ? dlsym(library, name) : nullptr;
        ok = ok && address;
        return reinterpret_cast<T>(address);
    }
#define X11(name, type, ...) type (*name)(__VA_ARGS__) = get<decltype(name)>(lib, "X" #name)
    X11(OpenDisplay, Display*, const char*);
    X11(CloseDisplay, int, Display*);
    X11(DefaultScreen, int, Display*);
    X11(TranslateCoordinates, int, Display*, Id, Id, int, int, int*, int*, Id*);
    X11(GetDefault, char*, Display*, const char*, const char*);
    X11(CreateFontCursor, Id, Display*, unsigned);
    X11(FreeCursor, int, Display*, Id);
    X11(DefineCursor, int, Display*, Id, Id);
    X11(DefaultRootWindow, Id, Display*);
    X11(DefaultDepth, int, Display*, int);
    X11(DefaultVisual, Visual*, Display*, int);
    X11(DefaultColormap, Id, Display*, int);
    X11(DisplayWidth, int, Display*, int);
    X11(DisplayHeight, int, Display*, int);
    X11(ConnectionNumber, int, Display*);
    X11(InternAtom, Id, Display*, const char*, int);
    X11(CreateSimpleWindow, Id, Display*, Id, int, int, unsigned, unsigned, unsigned, Id, Id);
    X11(DestroyWindow, int, Display*, Id);
    X11(MapRaised, int, Display*, Id);
    X11(SelectInput, int, Display*, Id, long);
    X11(StoreName, int, Display*, Id, const char*);
    X11(ChangeProperty, int, Display*, Id, Id, Id, int, int, const unsigned char*, int);
    X11(SetWMProtocols, int, Display*, Id, Id*, int);
    X11(SetWMNormalHints, void, Display*, Id, Hints*);
    X11(CreateGC, GC*, Display*, Id, Id, void*);
    X11(FreeGC, int, Display*, GC*);
    X11(CreatePixmap, Id, Display*, Id, unsigned, unsigned, unsigned);
    X11(FreePixmap, int, Display*, Id);
    X11(SetForeground, int, Display*, GC*, Id);
    X11(SetClipRectangles, int, Display*, GC*, int, int, Rectangle*, int, int);
    X11(SetClipMask, int, Display*, GC*, Id);
    X11(SetLineAttributes, int, Display*, GC*, unsigned, int, int, int);
    X11(FillRectangle, int, Display*, Id, GC*, int, int, unsigned, unsigned);
    X11(FillArc, int, Display*, Id, GC*, int, int, unsigned, unsigned, int, int);
    X11(DrawLine, int, Display*, Id, GC*, int, int, int, int);
    X11(CopyArea, int, Display*, Id, Id, GC*, int, int, unsigned, unsigned, int, int);
    X11(CreateImage, Image*, Display*, Visual*, unsigned, int, int, char*, unsigned, unsigned, int, int);
    X11(DestroyImage, int, Image*);
    X11(PutImage, int, Display*, Id, GC*, Image*, int, int, int, int, unsigned, unsigned);
    X11(SetSelectionOwner, int, Display*, Id, Id, Id);
    X11(GetSelectionOwner, Id, Display*, Id);
    X11(ConvertSelection, int, Display*, Id, Id, Id, Id, Id);
    X11(SendEvent, int, Display*, Id, int, long, Event*);
    X11(CheckTypedWindowEvent, int, Display*, Id, int, Event*);
    X11(GetWindowProperty, int, Display*, Id, Id, long, long, int, Id, Id*, int*, Id*, Id*, unsigned char**);
    X11(DeleteProperty, int, Display*, Id, Id);
    X11(Free, int, void*);
    X11(ExtendedMaxRequestSize, long, Display*);
    X11(MaxRequestSize, long, Display*);
    X11(Pending, int, Display*);
    X11(NextEvent, int, Display*, Event*);
    X11(FilterEvent, int, Event*, Id);
    X11(Flush, int, Display*);
    X11(LookupKeysym, Id, Key*, int);
    X11(LookupString, int, Key*, char*, int, Id*, void*);
    X11(OpenIM, Method*, Display*, void*, char*, char*);
    X11(CloseIM, int, Method*);
    X11(CreateIC, Context*, Method*, ...);
    X11(DestroyIC, void, Context*);
    X11(SetICFocus, void, Context*);
    X11(UnsetICFocus, void, Context*);
    X11(utf8LookupString, int, Context*, Key*, char*, int, Id*, int*);
#undef X11
#define XFT(name, type, ...) type (*name)(__VA_ARGS__) = get<decltype(name)>(ft, "Xft" #name)
    XFT(FontOpenName, Font*, Display*, int, const char*);
    XFT(CharExists, int, Display*, Font*, unsigned);
    XFT(FontClose, void, Display*, Font*);
    XFT(DrawCreate, Text*, Display*, Id, Visual*, Id);
    XFT(DrawDestroy, void, Text*);
    XFT(TextExtentsUtf8, void, Display*, Font*, const unsigned char*, int, Extents*);
    XFT(DrawSetClipRectangles, int, Text*, int, int, const Rectangle*, int);
    XFT(DrawStringUtf8, void, Text*, const Ink*, Font*, int, int, const unsigned char*, int);
#undef XFT
    ~System() {
        if (ft)
            dlclose(ft);
        if (lib)
            dlclose(lib);
    }
};
} // namespace hap::rt::lib::ui::display::x11
