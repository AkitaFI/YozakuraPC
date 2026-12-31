/* Desktop GLFW is embedded in raylib. All functions run on its render thread. */
#include "raylib.h"
#include "rlgl.h"
#include "external/glad.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <stdlib.h>

enum { WINDOWED = 0, BORDERLESS = 1, EXCLUSIVE = 2 };
typedef struct { int w, h, hz; } Mode;
typedef struct { int x, y, w, h; } Bounds;

/* Keep Rust's range 0..count valid even if GLFW is between monitors. */
static Mode fallback = {1280, 720, 0};
static Mode *modes = &fallback;
static int count = 1, desktop, sync_interval = -1;
static GLFWmonitor *selected;
/* Editing another monitor's settings must not overwrite the original desktop
   mode needed to roll back an exclusive switch. */
static GLFWmonitor *exclusive;
static Mode saved_desktop;

static Mode as_mode(const GLFWvidmode *v) {
    return (Mode){v->width, v->height, v->refreshRate};
}

static int compare_modes(const void *a, const void *b) {
    const Mode *l = a, *r = b;
    if (l->w != r->w) return l->w - r->w;
    if (l->h != r->h) return l->h - r->h;
    return l->hz - r->hz;
}

static GLFWmonitor *monitor_at(int idx) {
    if (!glfwGetCurrentContext()) return NULL;
    int n = 0;
    GLFWmonitor **list = glfwGetMonitors(&n);
    return list && (unsigned)idx < (unsigned)n ? list[idx] : NULL;
}

static int index_of(GLFWmonitor *monitor) {
    if (!monitor || !glfwGetCurrentContext()) return -1;
    int n = 0;
    GLFWmonitor **list = glfwGetMonitors(&n);
    for (int i = 0; list && i < n; ++i) if (list[i] == monitor) return i;
    return -1;
}

int ds_monitor_count(void) {
    int n = 0;
    if (glfwGetCurrentContext()) glfwGetMonitors(&n);
    return n > 0 ? n : 1;
}

int ds_monitor_current(void) {
    int idx = index_of(selected);
    return idx >= 0 ? idx : 0;
}

const char *ds_monitor_name(int idx) {
    GLFWmonitor *monitor = monitor_at(idx);
    const char *name = monitor ? glfwGetMonitorName(monitor) : NULL;
    return name && *name ? name : "Display";
}

static void add_canvas(Mode *list, int *n, int w, int h) {
    for (int i = 0; i < *n; ++i) if (list[i].w == w && list[i].h == h) return;
    list[(*n)++] = (Mode){w, h, 0};
}

/* Preview a monitor's catalogue without moving the window or changing modes.
   Publish the new list atomically only after enumeration succeeds. */
int ds_select_monitor(int idx) {
    GLFWmonitor *monitor = monitor_at(idx);
    if (!monitor) return 0;
    const GLFWvidmode *v = glfwGetVideoMode(monitor);
    if (!v || v->width < 1 || v->height < 1) return 0;
    Mode native = monitor == exclusive ? saved_desktop : as_mode(v);
    int n = 0;
    const GLFWvidmode *list = glfwGetVideoModes(monitor, &n);
    if (!list || n < 0) n = 0;
    static const int canvas[][2] = {
        {800,450}, {960,540}, {1024,576}, {1280,720}, {1366,768},
        {1600,900}, {1920,1080}, {2560,1440}, {3840,2160}
    };
    const size_t extra = sizeof canvas / sizeof canvas[0];
    Mode *next = malloc(((size_t)n + extra + 2) * sizeof(*next));
    if (!next) return 0;
    int length = 0;
    /* Virtual displays can omit the desktop in their published mode list, or
       report its refresh as unknown (zero). Keep it selectable regardless. */
    next[length++] = native;
    for (int i = 0; i < n; ++i) {
        Mode m = as_mode(list + i);
        if (m.w < 800 || m.h < 450 || m.hz <= 0) continue;
        if (list[i].redBits + list[i].greenBits + list[i].blueBits < 24) continue;
        next[length++] = m;
    }
    /* Zero Hz marks a render size, never a request to switch the display. */
    for (size_t i = 0; i < extra; ++i)
        add_canvas(next, &length, canvas[i][0], canvas[i][1]);
#ifdef __APPLE__
    /* GLFW's Cocoa video modes and work area use points. Offer an additional
       1:1 Retina render target without passing physical pixels to Cocoa. */
    float sx = 1.0f, sy = 1.0f;
    glfwGetMonitorContentScale(monitor, &sx, &sy);
    if (sx > 1.0f && sy > 1.0f)
        add_canvas(next, &length, (int)(native.w*sx + 0.5f), (int)(native.h*sy + 0.5f));
#endif
    qsort(next, (size_t)length, sizeof(*next), compare_modes);
    int unique = 0, native_idx = 0;
    for (int i = 0; i < length; ++i) {
        if (unique && !compare_modes(next + unique - 1, next + i)) continue;
        if (!compare_modes(&native, next + i)) native_idx = unique;
        next[unique++] = next[i];
    }
    if (modes != &fallback) free(modes);
    selected = monitor;
    modes = next;
    count = unique;
    desktop = native_idx;
    return 1;
}

static void monitor_change(GLFWmonitor *monitor, int event) {
    if (event != GLFW_DISCONNECTED) return;
    /* GLFW invalidates this handle when the callback returns. Keep the old
       catalogue for existing Rust indices until the next explicit selection. */
    if (monitor == selected) selected = NULL;
    if (monitor == exclusive) exclusive = NULL;
}

#ifdef __APPLE__
/* A window can move between Retina and 1x displays without a resize event.
   raylib handles logical window dimensions; only the viewport changes here. */
static void backing_size(GLFWwindow *w, int width, int height) {
    if (width > 0 && height > 0 && glfwGetCurrentContext() == w)
        rlViewport(0, 0, width, height);
}
#endif

void ds_init(void) {
    if (modes != &fallback) free(modes);
    modes = &fallback;
    count = 1;
    desktop = 0;
    selected = exclusive = NULL;
    sync_interval = -1;
    GLFWwindow *w = glfwGetCurrentContext();
    if (!w) return;
    glfwSetMonitorCallback(monitor_change);
#ifdef __APPLE__
    glfwSetFramebufferSizeCallback(w, backing_size);
#endif
    if (!ds_select_monitor(GetCurrentMonitor())) ds_select_monitor(0);
}

int ds_count(void) { return count; }
int ds_desktop(void) { return desktop; }
int ds_width(int i) { return (unsigned)i < (unsigned)count ? modes[i].w : 0; }
int ds_height(int i) { return (unsigned)i < (unsigned)count ? modes[i].h : 0; }
int ds_hz(int i) { return (unsigned)i < (unsigned)count ? modes[i].hz : 0; }

/* Use the same GLAD dispatch table as raylib, including on macOS and GLX. */
static const char *gl_string(GLenum key) {
    const GLubyte *s = glfwGetCurrentContext() && glGetString ? glGetString(key) : NULL;
    return s ? (const char *)s : "";
}
const char *ds_gpu(void) { return gl_string(GL_RENDERER); }
const char *ds_vendor(void) { return gl_string(GL_VENDOR); }
const char *ds_gl_version(void) { return gl_string(GL_VERSION); }
int ds_max_texture(void) {
    GLint size = 0;
    if (glfwGetCurrentContext() && glGetIntegerv) glGetIntegerv(GL_MAX_TEXTURE_SIZE, &size);
    return size;
}

void ds_sync(int vsync) {
    sync_interval = vsync != 0;
    if (glfwGetCurrentContext()) glfwSwapInterval(sync_interval);
}

static void decoration(int frameless) {
    if (frameless) SetWindowState(FLAG_WINDOW_UNDECORATED);
    else ClearWindowState(FLAG_WINDOW_UNDECORATED);
}

/* GLFW positions the client rectangle, not the frame. Scale down only if
   required, preserving the selected aspect ratio even with a large DPI. */
static int fit_window(GLFWwindow *window, GLFWmonitor *monitor, Mode m, Bounds *out) {
    int x, y, width, height, left, top, right, bottom;
    glfwGetMonitorWorkarea(monitor, &x, &y, &width, &height);
    glfwGetWindowFrameSize(window, &left, &top, &right, &bottom);
    width -= left + right;
    height -= top + bottom;
    if (width <= 0 || height <= 0) return 0;
    double scale = 1.0;
    if (m.w > width) scale = (double)width / m.w;
    if (m.h * scale > height) scale = (double)height / m.h;
    out->w = (int)(m.w * scale + 0.5);
    out->h = (int)(m.h * scale + 0.5);
    out->x = x + left + (width - out->w) / 2;
    out->y = y + top + (height - out->h) / 2;
    return out->w > 0 && out->h > 0;
}

static void attach(GLFWwindow *w, GLFWmonitor *monitor, Mode m) {
    glfwSetWindowMonitor(w, monitor, 0, 0, m.w, m.h, m.hz > 1 ? m.hz : GLFW_DONT_CARE);
}

static void place(GLFWwindow *w, Bounds b) {
    glfwSetWindowMonitor(w, NULL, b.x, b.y, b.w, b.h, GLFW_DONT_CARE);
}

static int size_applied(GLFWwindow *w, Bounds b, int mode) {
    int width, height;
#if defined(__linux__)
    /* X11/XWayland can defer ConfigureNotify until the WM has negotiated
       frame extents. Bound the wait even when a tiling WM imposes its size. */
    double deadline = glfwGetTime() + 0.20;
    do {
        glfwPollEvents();
        glfwGetWindowSize(w, &width, &height);
        if (width == b.w && height == b.h && GetScreenWidth() == width &&
            GetScreenHeight() == height) break;
        glfwWaitEventsTimeout(0.01);
    } while (glfwGetTime() < deadline);
    glfwGetWindowSize(w, &width, &height);
    if (width <= 0 || height <= 0) return 0;
    if (mode == EXCLUSIVE && (width != b.w || height != b.h)) return 0;
#else
    (void)mode;
    glfwGetWindowSize(w, &width, &height);
    if (width != b.w || height != b.h) return 0;
#endif
    if (GetScreenWidth() != width || GetScreenHeight() != height) SetWindowSize(width, height);
    return GetScreenWidth() == width && GetScreenHeight() == height && !glfwGetError(NULL);
}

static int apply_mode(GLFWwindow *w, GLFWmonitor *monitor, int mode, Mode m) {
    Bounds b = {0};
    if (mode == EXCLUSIVE) {
        decoration(0);
        attach(w, monitor, m);
        if (glfwGetWindowMonitor(w) != monitor) return 0;
        const GLFWvidmode *actual = glfwGetVideoMode(monitor);
        if (!actual || actual->width != m.w || actual->height != m.h ||
            (m.hz > 1 && actual->refreshRate != m.hz)) return 0;
        b.w = m.w;
        b.h = m.h;
    } else {
        /* Detach first so GLFW restores the original desktop and work area. */
        if (glfwGetWindowMonitor(w)) {
            glfwGetMonitorPos(monitor, &b.x, &b.y);
            b.w = modes[desktop].w;
            b.h = modes[desktop].h;
            place(w, b);
        }
        decoration(mode == BORDERLESS);
        if (mode == BORDERLESS) {
            const GLFWvidmode *native = glfwGetVideoMode(monitor);
            if (!native) return 0;
            glfwGetMonitorPos(monitor, &b.x, &b.y);
            b.w = native->width;
            b.h = native->height;
        } else if (!fit_window(w, monitor, m, &b)) return 0;
        place(w, b);
        if (glfwGetWindowMonitor(w)) return 0;
    }
    return size_applied(w, b, mode) && index_of(monitor) >= 0;
}

int ds_apply(int mode, int idx) {
    if ((unsigned)mode > EXCLUSIVE || (unsigned)idx >= (unsigned)count ||
        (mode == EXCLUSIVE && modes[idx].hz == 0 && idx != desktop)) return 0;
    GLFWwindow *w = glfwGetCurrentContext();
    GLFWmonitor *monitor = selected;
    if (!w || index_of(monitor) < 0) return 0;
    GLFWmonitor *old_monitor = glfwGetWindowMonitor(w);
    Bounds old = {0};
    Mode old_mode = {0};
    int hidden = IsWindowHidden(), frameless = IsWindowState(FLAG_WINDOW_UNDECORATED);
    if (old_monitor) {
        const GLFWvidmode *v = glfwGetVideoMode(old_monitor);
        if (!v) return 0;
        old_mode = as_mode(v);
    } else {
        glfwGetWindowPos(w, &old.x, &old.y);
        glfwGetWindowSize(w, &old.w, &old.h);
    }
    glfwGetError(NULL);
    int success = apply_mode(w, monitor, mode, modes[idx]);
    if (success) {
        exclusive = mode == EXCLUSIVE ? monitor : NULL;
        if (exclusive) saved_desktop = modes[desktop];
    } else {
        /* Reject an unrequested nearest mode. A disconnected monitor cannot
           be restored; GLFW already detached its window in that case. */
        decoration(frameless);
        if (old_monitor) {
            if (index_of(old_monitor) >= 0) attach(w, old_monitor, old_mode);
        } else {
            place(w, old);
            if (hidden) glfwHideWindow(w);
        }
    }
    if (sync_interval >= 0) glfwSwapInterval(sync_interval);
    return success;
}

void ds_show(void) {
    if (!glfwGetCurrentContext()) return;
    ClearWindowState(FLAG_WINDOW_HIDDEN);
    SetWindowFocused();
}
