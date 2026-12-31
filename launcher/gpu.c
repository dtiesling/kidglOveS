#define _GNU_SOURCE
#include "gpu.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The few names needed from EGL/egl.h and GLES3/gl3.h, so that nothing has to be installed to build this. */
typedef void *Handle;
enum {
    EGL_NONE = 0x3038, EGL_SURFACE_TYPE = 0x3033, EGL_PBUFFER_BIT = 1, EGL_RENDERABLE_TYPE = 0x3040, EGL_ES2_BIT = 4, EGL_ES3_BIT = 0x40,
    EGL_WIDTH = 0x3057, EGL_HEIGHT = 0x3056, EGL_CONTEXT_MAJOR = 0x3098, EGL_CONTEXT_MINOR = 0x30FB, EGL_ES_API = 0x30A0,
    EGL_PLATFORM_SURFACELESS = 0x31DD,

    GL_TEXTURE_2D = 0x0DE1, GL_RGBA = 0x1908, GL_RGBA8 = 0x8058, GL_UNSIGNED_BYTE = 0x1401, GL_MIN_FILTER = 0x2801, GL_NEAREST = 0x2600,
    GL_FRAMEBUFFER = 0x8D40, GL_READ_FRAMEBUFFER = 0x8CA8, GL_COLOR_ATTACHMENT0 = 0x8CE0, GL_RENDERBUFFER = 0x8D41,
    GL_DEPTH_ATTACHMENT = 0x8D00, GL_DEPTH_STENCIL_ATTACHMENT = 0x821A, GL_DEPTH_COMPONENT24 = 0x81A6, GL_DEPTH24_STENCIL8 = 0x88F0,
    GL_FRAMEBUFFER_COMPLETE = 0x8CD5, GL_PIXEL_PACK_BUFFER = 0x88EB, GL_STREAM_READ = 0x88E1, GL_MAP_READ_BIT = 1,
    GL_PACK_ALIGNMENT = 0x0D05, GL_PACK_ROW_LENGTH = 0x0D02, GL_RENDERER = 0x1F01, GL_VERSION = 0x1F02, GL_COLOR_BUFFER_BIT = 0x4000,
};

static struct {
    void *(*GetProcAddress)(const char *);
    Handle (*GetDisplay)(void *);
    unsigned (*Initialize)(Handle, int *, int *), (*BindAPI)(unsigned);
    unsigned (*ChooseConfig)(Handle, const int *, Handle *, int, int *);
    Handle (*CreateContext)(Handle, Handle, Handle, const int *), (*CreatePbufferSurface)(Handle, Handle, const int *);
    unsigned (*MakeCurrent)(Handle, Handle, Handle, Handle);
} egl;

static struct {
    void (*GenTextures)(int, unsigned *), (*BindTexture)(unsigned, unsigned), (*TexParameteri)(unsigned, unsigned, int);
    void (*TexStorage2D)(unsigned, int, unsigned, int, int);
    void (*GenRenderbuffers)(int, unsigned *), (*BindRenderbuffer)(unsigned, unsigned), (*RenderbufferStorage)(unsigned, unsigned, int, int);
    void (*GenFramebuffers)(int, unsigned *), (*BindFramebuffer)(unsigned, unsigned);
    void (*FramebufferTexture2D)(unsigned, unsigned, unsigned, unsigned, int), (*FramebufferRenderbuffer)(unsigned, unsigned, unsigned, unsigned);
    unsigned (*CheckFramebufferStatus)(unsigned);
    void (*GenBuffers)(int, unsigned *), (*BindBuffer)(unsigned, unsigned), (*BufferData)(unsigned, long, const void *, unsigned);
    void *(*MapBufferRange)(unsigned, long, long, unsigned);
    unsigned char (*UnmapBuffer)(unsigned);
    void (*PixelStorei)(unsigned, int), (*ReadPixels)(int, int, int, int, unsigned, unsigned, void *), (*Clear)(unsigned);
    const char *(*GetString)(unsigned);
} gl;

static struct retro_hw_render_callback core;
static bool open_;
static unsigned fbo, max_w, max_h;
static struct { unsigned buffer, w, h; } fetch[2];     /* pictures on their way; w = 0: none */
static int next;
static uint32_t *picture;

static retro_proc_address_t get_proc(const char *name)
{
    void *p = egl.GetProcAddress(name);
    if (!p) p = dlsym(RTLD_DEFAULT, name);             /* EGL need not know the oldest ones */
    return (retro_proc_address_t)p;
}

static uintptr_t get_framebuffer(void) { return fbo; }

static bool load_egl(void)
{
    const char *lib = getenv("KG_EGL");
    void *so = dlopen(lib ? lib : "libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!so) { printf("graphics: %s\n", dlerror()); return false; }
#define GET(f) if (!(*(void **)&egl.f = dlsym(so, "egl" #f))) { printf("graphics: no egl" #f "\n"); return false; }
    GET(GetProcAddress) GET(GetDisplay) GET(Initialize) GET(BindAPI) GET(ChooseConfig) GET(CreateContext)
    GET(CreatePbufferSurface) GET(MakeCurrent)
#undef GET
    return true;
}

static bool load_gl(void)
{
#define GET(f) if (!(*(void **)&gl.f = (void *)get_proc("gl" #f))) { printf("graphics: no gl" #f "\n"); return false; }
    GET(GenTextures) GET(BindTexture) GET(TexParameteri) GET(TexStorage2D) GET(GenRenderbuffers) GET(BindRenderbuffer)
    GET(RenderbufferStorage) GET(GenFramebuffers) GET(BindFramebuffer) GET(FramebufferTexture2D) GET(FramebufferRenderbuffer)
    GET(CheckFramebufferStatus) GET(GenBuffers) GET(BindBuffer) GET(BufferData) GET(MapBufferRange) GET(UnmapBuffer)
    GET(PixelStorei) GET(ReadPixels) GET(Clear) GET(GetString)
#undef GET
    return true;
}

bool gpu_open(struct retro_hw_render_callback *want)
{
    int major = 3, minor = 0, n = 0;
    if (want->context_type == RETRO_HW_CONTEXT_OPENGLES_VERSION) { major = want->version_major; minor = want->version_minor; }
    else if (want->context_type != RETRO_HW_CONTEXT_OPENGLES3 && want->context_type != RETRO_HW_CONTEXT_OPENGLES2) return false;
    if (major < 3) { major = 3; minor = 0; }           /* 3.0 can do all that 2.0 can, and the fetching needs it */

    setenv("MESA_SHADER_CACHE_DIR", "/tmp/shaders", 0);        /* in memory: not one small file after the other on the card */
    setenv("MESA_SHADER_CACHE_MAX_SIZE", "32M", 0);
    if (!load_egl()) return false;
    Handle (*platform_display)(unsigned, void *, const int *) = (Handle (*)(unsigned, void *, const int *))egl.GetProcAddress("eglGetPlatformDisplayEXT");
    Handle display = NULL, config = NULL;
    /* The screen belongs to the launcher, so ask for the chip alone. */
    if (platform_display) display = platform_display(EGL_PLATFORM_SURFACELESS, NULL, NULL);
    if (!display || !egl.Initialize(display, NULL, NULL)) {
        display = egl.GetDisplay(NULL);
        if (!display || !egl.Initialize(display, NULL, NULL)) { printf("graphics: no chip\n"); return false; }
    }
    int pick[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_ES3_BIT, EGL_NONE };
    int version[] = { EGL_CONTEXT_MAJOR, major, EGL_CONTEXT_MINOR, minor, EGL_NONE };
    int tiny[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
    egl.BindAPI(EGL_ES_API);
    if (!egl.ChooseConfig(display, pick, &config, 1, &n) || n < 1) { printf("graphics: nothing suitable\n"); return false; }
    Handle context = egl.CreateContext(display, config, NULL, version);
    Handle surface = egl.CreatePbufferSurface(display, config, tiny);
    if (!context || !surface || !egl.MakeCurrent(display, surface, surface, context) || !load_gl()) {
        printf("graphics: no OpenGL ES %d.%d\n", major, minor);
        return false;
    }
    printf("graphics: %s, %s\n", gl.GetString(GL_RENDERER), gl.GetString(GL_VERSION));
    want->get_current_framebuffer = get_framebuffer;
    want->get_proc_address = get_proc;
    core = *want;
    return open_ = true;
}

bool gpu_used(void) { return open_; }

bool gpu_start(unsigned w, unsigned h)
{
    unsigned color, depth;
    if (!open_) return true;
    if (!w || !h || w > 4096 || h > 4096) return false;
    max_w = w;
    max_h = h;
    gl.GenTextures(1, &color);
    gl.BindTexture(GL_TEXTURE_2D, color);
    gl.TexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    gl.TexParameteri(GL_TEXTURE_2D, GL_MIN_FILTER, GL_NEAREST);
    gl.BindTexture(GL_TEXTURE_2D, 0);
    gl.GenFramebuffers(1, &fbo);
    gl.BindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    if (core.depth) {
        gl.GenRenderbuffers(1, &depth);
        gl.BindRenderbuffer(GL_RENDERBUFFER, depth);
        gl.RenderbufferStorage(GL_RENDERBUFFER, core.stencil ? GL_DEPTH24_STENCIL8 : GL_DEPTH_COMPONENT24, w, h);
        gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, core.stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
        gl.BindRenderbuffer(GL_RENDERBUFFER, 0);
    }
    bool ok = gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl.Clear(GL_COLOR_BUFFER_BIT);
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    for (int i = 0; i < 2; i++) {
        gl.GenBuffers(1, &fetch[i].buffer);
        gl.BindBuffer(GL_PIXEL_PACK_BUFFER, fetch[i].buffer);
        gl.BufferData(GL_PIXEL_PACK_BUFFER, (long)w * h * 4, NULL, GL_STREAM_READ);
    }
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    picture = malloc((size_t)w * h * 4);
    if (!ok || !picture) { printf("graphics: no room for the picture\n"); return false; }
    core.context_reset();
    return true;
}

/* Red and blue change places, and OpenGL has the lowest line first. */
static void take(const uint32_t *from, unsigned w, unsigned h)
{
    static uint32_t line[4096];
    for (unsigned y = 0; y < h; y++) {
        uint32_t *to = picture + (size_t)(core.bottom_left_origin ? h - 1 - y : y) * w;
        memcpy(line, from + (size_t)y * w, w * 4);     /* that memory may be slow to read bit by bit */
        for (unsigned x = 0; x < w; x++) {
            uint32_t p = line[x];
            to[x] = (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff);
        }
    }
}

const uint32_t *gpu_picture(unsigned w, unsigned h, unsigned *got_w, unsigned *got_h)
{
    bool got = false;
    if (w > max_w || h > max_h) return NULL;
    if (w && h) {
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        gl.BindBuffer(GL_PIXEL_PACK_BUFFER, fetch[next].buffer);
        gl.PixelStorei(GL_PACK_ALIGNMENT, 4);
        gl.PixelStorei(GL_PACK_ROW_LENGTH, 0);
        gl.ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        fetch[next].w = w;
        fetch[next].h = h;
    }
    next = !next;                                      /* now the older of the two */
    if (fetch[next].w) {
        size_t size = (size_t)fetch[next].w * fetch[next].h * 4;
        gl.BindBuffer(GL_PIXEL_PACK_BUFFER, fetch[next].buffer);
        const void *p = gl.MapBufferRange(GL_PIXEL_PACK_BUFFER, 0, size, GL_MAP_READ_BIT);
        if (p) {
            *got_w = fetch[next].w;
            *got_h = fetch[next].h;
            take(p, *got_w, *got_h);
            gl.UnmapBuffer(GL_PIXEL_PACK_BUFFER);
            got = true;
        }
        fetch[next].w = 0;
    }
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    return got ? picture : NULL;
}
