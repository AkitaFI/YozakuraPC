/* Windows / raylib 5.5. These functions must run on the render thread. */
#include "raylib.h"
#include <stdlib.h>

/* GLFW is already part of raylib.lib. Use its context, window and callbacks;
   in particular, never initialize a second instance or change Windows' mode
   behind GLFW's back. Only the following declarations are needed from GLFW. */
typedef struct GLFWwindow GLFWwindow;
typedef struct GLFWmonitor GLFWmonitor;
typedef struct GLFWvidmode {
    int width, height, redBits, greenBits, blueBits, refreshRate;
} GLFWvidmode;
extern GLFWwindow *glfwGetCurrentContext(void);
extern GLFWmonitor *glfwGetPrimaryMonitor(void);
extern GLFWmonitor *glfwGetWindowMonitor(GLFWwindow *);
extern void glfwGetMonitorPos(GLFWmonitor *, int *, int *);
extern void glfwGetMonitorWorkarea(GLFWmonitor *, int *, int *, int *, int *);
extern const GLFWvidmode *glfwGetVideoMode(GLFWmonitor *);
extern const GLFWvidmode *glfwGetVideoModes(GLFWmonitor *, int *);
extern void glfwGetWindowFrameSize(GLFWwindow *, int *, int *, int *, int *);
extern void glfwGetWindowSize(GLFWwindow *, int *, int *);
extern void glfwGetWindowPos(GLFWwindow *, int *, int *);
extern void glfwSetWindowMonitor(GLFWwindow *, GLFWmonitor *, int, int, int, int, int);
extern void glfwHideWindow(GLFWwindow *);
extern void glfwSwapInterval(int);
extern int glfwGetError(const char **);
__declspec(dllimport) const unsigned char *__stdcall glGetString(unsigned int);

enum { WINDOWED = 0, BORDERLESS = 1, EXCLUSIVE = 2, ANY_HZ = -1 };
typedef struct { int w, h, hz; } Mode;
typedef struct { int x, y, w, h; } Bounds;
static Mode *modes;
static int count, desktop = -1, sync_interval = -1;

static Mode as_mode(const GLFWvidmode *v) {
    Mode m = {v->width, v->height, v->refreshRate};
    return m;
}

static int compare_modes(const void *a, const void *b) {
    const Mode *l = a, *r = b;
    if (l->w != r->w) return l->w - r->w;
    if (l->h != r->h) return l->h - r->h;
    return l->hz - r->hz;
}

void ds_init(void) {
    free(modes);
    modes = NULL;
    count = 0;
    desktop = -1;
    sync_interval = -1;
    if (!glfwGetCurrentContext()) return;
    GLFWmonitor *monitor = glfwGetPrimaryMonitor();
    if (!monitor) return;
    const GLFWvidmode *v = glfwGetVideoMode(monitor);
    if (!v) return;
    Mode native = as_mode(v);
    int n = 0;
    const GLFWvidmode *list = glfwGetVideoModes(monitor, &n);
    if (!list) n = 0;
    static const int canvas[][2] = {{800,450},{960,540},{1024,576},{1280,720},{1366,768},{1600,900},{1920,1080},{2560,1440},{3840,2160}};
    const size_t extra = sizeof canvas/sizeof canvas[0];
    modes = malloc(((size_t)n + extra + 1) * sizeof(*modes));
    if (!modes) return;
    /* Virtual displays can omit the current desktop mode in their list. */
    modes[count++] = native;
    for (int i = 0; i < n; ++i) {
        Mode m = as_mode(list + i);
        if (m.w < 960 || m.h < 540 || m.w > native.w || m.h > native.h) continue;
        if (list[i].redBits + list[i].greenBits + list[i].blueBits < 24) continue;
        modes[count++] = m;
    }
    /* Synthetic sizes are only valid for a window or the 3D render target.
       Their zero refresh rate distinguishes them from real monitor modes. */
    for (size_t j=0; j<extra; ++j) {
        int w=canvas[j][0], h=canvas[j][1], exists=0;
        for (int i=0; i<count; ++i) if (modes[i].w==w && modes[i].h==h) exists=1;
        if (!exists) modes[count++]=(Mode){w,h,0};
    }
    qsort(modes, (size_t)count, sizeof(*modes), compare_modes);
    int unique = 0;
    for (int i = 0; i < count; ++i) {
        if (unique && !compare_modes(modes + unique - 1, modes + i)) continue;
        if (!compare_modes(&native, modes + i)) desktop = unique;
        modes[unique++] = modes[i];
    }
    count = unique;
}

int ds_count(void) { return count; }
int ds_desktop(void) { return desktop; }
int ds_width(int i) { return (unsigned)i < (unsigned)count ? modes[i].w : 0; }
int ds_height(int i) { return (unsigned)i < (unsigned)count ? modes[i].h : 0; }
int ds_hz(int i) { return (unsigned)i < (unsigned)count ? modes[i].hz : 0; }

const char *ds_gpu(void) {
    const unsigned char *name = glfwGetCurrentContext() ? glGetString(0x1F01 /* GL_RENDERER */) : NULL;
    return name ? (const char *)name : "";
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
    glfwSetWindowMonitor(w, monitor, 0, 0, m.w, m.h, m.hz > 1 ? m.hz : ANY_HZ);
}

static void place(GLFWwindow *w, Bounds b) {
    glfwSetWindowMonitor(w, NULL, b.x, b.y, b.w, b.h, ANY_HZ);
}

static int apply_mode(GLFWwindow *w, GLFWmonitor *primary, int mode, Mode m) {
    Bounds b = {0};
    if (mode == EXCLUSIVE) {
        decoration(0);
        attach(w, primary, m);
        const GLFWvidmode *actual = glfwGetVideoMode(primary);
        if (!actual || glfwGetWindowMonitor(w) != primary ||
            actual->width != m.w || actual->height != m.h ||
            (m.hz > 1 && actual->refreshRate != m.hz)) return 0;
        b.w = m.w;
        b.h = m.h;
    } else {
        /* Detach first: the work area and DPI are for the exclusive mode
           until GLFW restores the desktop resolution. */
        if (glfwGetWindowMonitor(w)) {
            glfwGetMonitorPos(primary, &b.x, &b.y);
            b.w = modes[desktop].w;
            b.h = modes[desktop].h;
            place(w, b);
        }
        decoration(mode == BORDERLESS);
        if (mode == BORDERLESS) {
            const GLFWvidmode *native = glfwGetVideoMode(primary);
            if (!native) return 0;
            glfwGetMonitorPos(primary, &b.x, &b.y);
            b.w = native->width;
            b.h = native->height;
        } else if (!fit_window(w, primary, m, &b)) return 0;
        place(w, b);
        if (glfwGetWindowMonitor(w)) return 0;
    }
    /* Win32 sends WM_SIZE synchronously. raylib's registered callback updates
       both the GL viewport and logical dimensions. Avoid ToggleFullscreen:
       it ignores Hz and causes the callback to skip the logical size update. */
    int width, height;
    glfwGetWindowSize(w, &width, &height);
    if (width != b.w || height != b.h) return 0;
    if (GetScreenWidth() != width || GetScreenHeight() != height) SetWindowSize(width, height);
    return GetScreenWidth() == width && GetScreenHeight() == height && !glfwGetError(NULL);
}

int ds_apply(int mode, int idx) {
    if ((unsigned)mode > EXCLUSIVE || (unsigned)idx >= (unsigned)count || (mode == EXCLUSIVE && modes[idx].hz == 0 && idx != desktop)) return 0;
    GLFWwindow *w = glfwGetCurrentContext();
    GLFWmonitor *monitor = glfwGetPrimaryMonitor();
    if (!w || !monitor) return 0;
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
    if (!success) {
        /* GLFW may select a nearest available mode if the monitor changed.
           Reject it instead of claiming the requested settings were applied. */
        decoration(frameless);
        if (old_monitor) attach(w, old_monitor, old_mode);
        else {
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
