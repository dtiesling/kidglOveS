#define _GNU_SOURCE
#include "game.h"
#include "gpu.h"
#include "plat.h"
#include "screens.h"
#include "vendor/libretro.h"
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define SNAPSHOT_EVERY 30000               /* ms between safety copies of the game */
#define PHOTO_AFTER 10                     /* seconds into a game its picture is taken */
#define STUCK_AFTER 15                     /* seconds without a frame */
#define LID_OPEN 60                        /* frames, while changing discs */
#define NEXT_DISC (K_SELECT | K_L2 | K_R2)

static struct {
    void (*init)(void), (*deinit)(void), (*run)(void), (*unload)(void);
    void (*set_environment)(retro_environment_t);
    void (*set_video)(retro_video_refresh_t);
    void (*set_audio)(retro_audio_sample_t);
    void (*set_audio_batch)(retro_audio_sample_batch_t);
    void (*set_input_poll)(retro_input_poll_t);
    void (*set_input_state)(retro_input_state_t);
    void (*system_info)(struct retro_system_info *);
    void (*av_info)(struct retro_system_av_info *);
    void (*port_device)(unsigned, unsigned);
    bool (*load)(const struct retro_game_info *);
    size_t (*state_size)(void);
    bool (*state_save)(void *, size_t), (*state_load)(const void *, size_t);
    void *(*mem)(unsigned);
    size_t (*mem_size)(unsigned);
} core;

static enum retro_pixel_format pixfmt = RETRO_PIXEL_FORMAT_0RGB1555;
static struct retro_system_av_info av;
static float want_aspect;
static bool drew;
static const Game *game;
static char saves_dir[512] = "/tmp";       /* for emulators that write files of their own */
static struct retro_disk_control_callback discs;

/* ---- picture ---- */
typedef struct { short a, b, t; } Tap;     /* blend texel a towards b by t/256 */
static Tap tap_x[W], tap_y[H];
static int out_w, out_h, map_w, map_h;

/* Crisp pixels with just the seams softened, so odd scales don't shimmer. */
static void map_axis(Tap *t, int dst, int src)
{
    float s = (float)dst / src;
    for (int i = 0; i < dst; i++) {
        float p = (i + 0.5f) / s, edge = roundf(p), d = (p - edge) * s;
        int b = (int)edge, a = b - 1;
        float w = d <= -0.5f ? 0 : d >= 0.5f ? 1 : d + 0.5f;
        if (a < 0) a = 0;
        if (b > src - 1) b = src - 1;
        t[i] = (Tap){ a, b, (short)(w * 256) };
    }
}

static void layout(int w, int h)
{
    if (w == map_w && h == map_h) return;
    map_w = w;
    map_h = h;
    float aspect = want_aspect > 0 ? want_aspect : (float)w / h;
    out_w = W;
    out_h = (int)(W / aspect + 0.5f);
    if (out_h > H) { out_h = H; out_w = (int)(H * aspect + 0.5f); }
    if (want_aspect <= 0 && W / w >= 1 && H / h >= 1) {
        int k = W / w < H / h ? W / w : H / h;         /* whole pixels when it nearly fills the screen */
        if (w * k * 10 >= out_w * 9) { out_w = w * k; out_h = h * k; }
    }
    map_axis(tap_x, out_w, w);
    map_axis(tap_y, out_h, h);
}

static inline Px blend(Px a, Px b, int t)
{
    return ((((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8) & 0xff00ff)
         | ((((a & 0x00ff00) * (256 - t) + (b & 0x00ff00) * t) >> 8) & 0x00ff00);
}

static void widen(const void *row, int w, Px *out)
{
    static Px line[4096];
    if (w > 4096) w = 4096;
    if (pixfmt == RETRO_PIXEL_FORMAT_XRGB8888) {
        for (int i = 0; i < w; i++) line[i] = ((const uint32_t *)row)[i] & 0xffffff;
    } else {
        const uint16_t *s = row;
        if (pixfmt == RETRO_PIXEL_FORMAT_RGB565)
            for (int i = 0; i < w; i++) {
                Px r = s[i] >> 11, g = s[i] >> 5 & 63, b = s[i] & 31;
                line[i] = (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
            }
        else
            for (int i = 0; i < w; i++) {
                Px r = s[i] >> 10 & 31, g = s[i] >> 5 & 31, b = s[i] & 31;
                line[i] = (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
            }
    }
    for (int i = 0; i < out_w; i++) {
        Tap t = tap_x[i];
        out[i] = t.t == 0 ? line[t.a] : t.t == 256 ? line[t.b] : blend(line[t.a], line[t.b], t.t);
    }
}

static void on_video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    static Px row[2][W];
    if (gpu_used()) {                      /* a new one is ready there, or not */
        bool fresh = data == RETRO_HW_FRAME_BUFFER_VALID;
        data = gpu_picture(fresh ? w : 0, fresh ? h : 0, &w, &h);
        pitch = w * sizeof(uint32_t);
    }
    if (!data || data == RETRO_HW_FRAME_BUFFER_VALID || !w || !h || h > 4096) return;
    layout(w, h);
    if (out_h < H || out_w < W) memset(fb, 0, sizeof fb);
    Px *dst = fb + (H - out_h) / 2 * W + (W - out_w) / 2;
    int have[2] = { -1, -1 };
    for (int y = 0; y < out_h; y++, dst += W) {
        Tap t = tap_y[y];
        int need[2] = { t.t == 256 ? t.b : t.a, t.t == 0 ? t.a : t.b };
        Px *src[2];
        for (int k = 0; k < 2; k++) {
            int slot = need[k] & 1;
            if (have[slot] != need[k]) {
                widen((const char *)data + need[k] * pitch, w, row[slot]);
                have[slot] = need[k];
            }
            src[k] = row[slot];
        }
        if (need[0] == need[1]) memcpy(dst, src[0], out_w * sizeof(Px));
        else for (int x = 0; x < out_w; x++) dst[x] = blend(src[0][x], src[1][x], t.t);
    }
    drew = true;
}

/* ---- sound ---- */
static int16_t in_buf[2 * 8192];
static size_t in_n;
static bool sound_on;

static size_t on_audio_batch(const int16_t *d, size_t n)
{
    size_t room = 8192 - in_n, k = n < room ? n : room;
    memcpy(in_buf + in_n * 2, d, k * 4);
    in_n += k;
    return n;
}

static void on_audio(int16_t l, int16_t r) { int16_t f[2] = { l, r }; on_audio_batch(f, 1); }

static int gain(void)
{
    int v = state.volume * settings.max_volume / 100;  /* 0..100 */
    return v * v * 256 / 10000;                        /* ears hear loudness on a curve */
}

/* False for a game without any sound too (2048): it could not set the pace, so the clock has to. */
static bool sound_open(void) { return av.timing.sample_rate >= 1 && plat_audio_open(); }

static void play_sound(void)
{
    static int16_t out[2 * 16384];
    static int16_t last[2];
    static double pos;                     /* where we are, in input frames; -1..0 is `last` */
    double step = av.timing.sample_rate / AUDIO_RATE;
    int g = gain();
    size_t n = 0;
    if (step <= 0 || !in_n) return;
    while (pos < (double)in_n - 1 && n < 16384) {
        int i = (int)floor(pos);
        int f = (int)((pos - i) * 256);
        for (int c = 0; c < 2; c++) {
            int a = i < 0 ? last[c] : in_buf[i * 2 + c], b = in_buf[(i + 1) * 2 + c];
            out[n * 2 + c] = (int16_t)(((a * (256 - f) + b * f) >> 8) * g >> 8);
        }
        n++;
        pos += step;
    }
    pos -= in_n;
    if (pos < -1) pos = -1;
    last[0] = in_buf[in_n * 2 - 2];
    last[1] = in_buf[in_n * 2 - 1];
    in_n = 0;
    if (sound_on && n) sound_on = plat_audio_write(out, n);   /* blocks: this sets the game's pace */
}

/* ---- buttons ---- */
static unsigned pad;                       /* what the game is allowed to see */

/* Each button of the usual controller, and which of ours it is. On the Nintendo 64, A is A and B is B, whatever
 * their places, because games ask for them by name. Its yellow C buttons are the right stick, and X and Y for the
 * two that are used most: up and left. Z is below on either side. */
static const unsigned usual_keys[14] = {
    K_B, K_Y, K_SELECT, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_X, K_L1, K_R1, K_L2, K_R2 };
static const unsigned n64_keys[14] = {     /* the emulator's names for them: see "alt-map" there */
    /* A */ K_A, /* B */ K_B, /* L */ K_L1, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, /* C down */ 0, /* C up */ K_X,
    /* C left */ K_Y, /* C right */ 0, /* Z */ K_L2 | K_R2, /* R */ K_R1 };

static int16_t on_input(unsigned port, unsigned device, unsigned index, unsigned id)
{
    const unsigned *key = game->sys->n64 ? n64_keys : usual_keys;
    if (port) return 0;
    if (device == RETRO_DEVICE_ANALOG && game->sys->n64 && index <= RETRO_DEVICE_INDEX_ANALOG_RIGHT)
        return id == RETRO_DEVICE_ID_ANALOG_X ? sticks[index].x : id == RETRO_DEVICE_ID_ANALOG_Y ? sticks[index].y : 0;
    if (device != RETRO_DEVICE_JOYPAD) return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
        int16_t m = 0;
        for (int i = 0; i < 14; i++) if (pad & key[i]) m |= 1 << i;
        return m;
    }
    return id < 14 && (pad & key[id]);
}

static void on_poll(void) {}

/* ---- what the emulator may ask for ---- */
static void on_log(enum retro_log_level level, const char *fmt, ...)
{
    if (level < RETRO_LOG_WARN) return;
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
}

/* The emulator's settings: "Colours; natural|plain|raw", the first being the usual one. Some draw nothing
 * at all until they have been told even that. Not so these: without it they start with other colours, which
 * look better, and games should go on looking the way they did. */
static const char *const untold[] = { "gambatte", "mgba", "fceumm", "snes9x", "genesis_plus_gx", "2048" };
static struct { char *key, *usual; } *usuals;
static int nusuals;

static void usuals_set(const struct retro_variable *v)
{
    for (int i = 0; i < nusuals; i++) { free(usuals[i].key); free(usuals[i].usual); }
    nusuals = 0;
    for (size_t i = 0; i < sizeof untold / sizeof *untold; i++) if (!strcmp(game->sys->core, untold[i])) return;
    for (; v && v->key; v++) {
        const char *p = v->value ? strstr(v->value, "; ") : NULL;
        void *more = p ? realloc(usuals, (nusuals + 1) * sizeof *usuals) : NULL;
        if (!more) continue;
        usuals = more;
        usuals[nusuals].key = strdup(v->key);
        usuals[nusuals++].usual = strndup(p + 2, strcspn(p + 2, "|"));
    }
}

static const char *tmp_dir(void) { const char *t = getenv("KG_TMP"); return t ? t : "/tmp"; }

static bool on_env(unsigned cmd, void *data)
{
    static const char *options[][2] = {
        { "gambatte_gb_colorization", "auto" },         /* the colours a Game Boy Color would pick */
        { "gambatte_gb_bootloader", "disabled" },
        { "mgba_skip_bios", "ON" },
        { "vb_3dmode", "anaglyph" },                    /* only the left eye's picture, in red on black: */
        { "vb_anaglyph_preset", "disabled" },
        { "vb_color_mode", "black & red" },
        /* As big as the real picture: twice that fits the screen exactly, and more is too much for the chip. */
        { "mupen64plus-43screensize", "320x240" },
        /* Copying pictures and depth back for the game to look at takes long. Games known to need it get it anyway. */
        { "mupen64plus-EnableCopyColorToRDRAM", "Off" },
        { "mupen64plus-EnableCopyDepthToRDRAM", "Off" },
        { "mupen64plus-HybridFilter", "False" },
        { "mupen64plus-FrameDuping", "True" },          /* to be told when there is no new picture */
        { "mupen64plus-alt-map", "True" },
    };
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        pixfmt = *(enum retro_pixel_format *)data;
        return pixfmt <= RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        /* That of the Nintendo 64 needs nothing from there, but writes a big list of games into it every time. */
        *(const char **)data = game->sys->n64 ? tmp_dir() : bios_folder();
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = saves_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = on_log;
        return true;
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
        return gpu_open(data);
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE:
        discs = data ? *(struct retro_disk_control_callback *)data : (struct retro_disk_control_callback){0};
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        usuals_set(data);
        return true;
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = false;
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        v->value = NULL;
        for (int i = 0; v->key && i < nusuals; i++)
            if (!strcmp(v->key, usuals[i].key)) v->value = usuals[i].usual;
        for (size_t i = 0; v->key && i < sizeof options / sizeof *options; i++)
            if (!strcmp(v->key, options[i][0])) v->value = options[i][1];
        if (v->key && !strcmp(v->key, "geolith_system_type")) v->value = bios_has("aes.zip") ? "aes" : "mvs";
        return v->value != NULL;
    }
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        av.geometry = *(struct retro_game_geometry *)data;
        map_w = 0;
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        av = *(struct retro_system_av_info *)data;
        map_w = 0;
        return true;
    }
    return false;
}

static bool core_open(const char *name)
{
    char p[256];
    const char *dir = getenv("KG_CORES");
    snprintf(p, sizeof p, "%s/%s_libretro.so", dir ? dir : "/usr/lib/libretro", name);
    void *so = dlopen(p, RTLD_NOW | RTLD_LOCAL);
    if (!so) { printf("%s\n", dlerror()); return false; }
#define GET(field, sym) if (!(*(void **)&core.field = dlsym(so, "retro_" sym))) { printf("%s: no " sym "\n", p); return false; }
    GET(init, "init") GET(deinit, "deinit") GET(run, "run") GET(unload, "unload_game")
    GET(set_environment, "set_environment") GET(set_video, "set_video_refresh") GET(set_audio, "set_audio_sample")
    GET(set_audio_batch, "set_audio_sample_batch") GET(set_input_poll, "set_input_poll")
    GET(set_input_state, "set_input_state") GET(system_info, "get_system_info") GET(av_info, "get_system_av_info")
    GET(port_device, "set_controller_port_device") GET(load, "load_game") GET(state_size, "serialize_size")
    GET(state_save, "serialize") GET(state_load, "unserialize") GET(mem, "get_memory_data") GET(mem_size, "get_memory_size")
#undef GET
    core.set_environment(on_env);
    core.init();
    core.set_video(on_video);
    core.set_audio(on_audio);
    core.set_audio_batch(on_audio_batch);
    core.set_input_poll(on_poll);
    core.set_input_state(on_input);
    return true;
}

/* ---- keeping progress ---- */
static void *sram_seen;                    /* cartridge save as last written to the card */

static void sram_load(void)
{
    char p[512];
    size_t n = core.mem_size(RETRO_MEMORY_SAVE_RAM), got;
    void *m = core.mem(RETRO_MEMORY_SAVE_RAM);
    if (!n || !m) return;
    save_path(game, "srm", p);
    unsigned char *d = file_read(p, &got, 1 << 24);
    if (d) memcpy(m, d, got < n ? got : n);
    free(d);
    if ((sram_seen = malloc(n))) memcpy(sram_seen, m, n);
}

static void sram_save(bool background)
{
    char p[512];
    size_t n = core.mem_size(RETRO_MEMORY_SAVE_RAM);
    void *m = core.mem(RETRO_MEMORY_SAVE_RAM);
    if (!sram_seen || !m || !memcmp(sram_seen, m, n)) return;
    memcpy(sram_seen, m, n);
    save_path(game, "srm", p);
    file_save(p, m, n, background);
}

static void progress_save(bool background)
{
    char p[512];
    sram_save(background);
    size_t n = core.state_size();
    void *b = n ? malloc(n) : NULL;
    if (b && core.state_save(b, n)) {
        save_path(game, "state", p);
        file_save(p, b, n, background);
    }
    free(b);
}

/* If going on from a saved moment crashed last time, don't fall into the same hole again. */
static void trap(bool set)
{
    char p[512];
    save_path(game, "loading", p);
    if (!set) { unlink(p); return; }
    file_save_plain(p, "x", 1);
}

static void progress_load(void)
{
    char p[512], bad[512];
    size_t n;
    save_path(game, "state", p);
    save_path(game, "loading", bad);
    if (access(bad, F_OK) == 0) {
        printf("%s: saved moment looks broken, setting it aside\n", game->id);
        unlink(bad);
        save_path(game, "state.bad", bad);
        rename(p, bad);
        return;
    }
    unsigned char *d = file_read(p, &n, 1 << 26);
    if (!d) return;
    trap(true);
    printf("%s: %s\n", game->id, core.state_load(d, n) ? "going on where it was left" : "could not go on from the saved moment");
    free(d);
}

/* ---- games on more than one disc ---- */
static unsigned disc_count(void) { return discs.get_num_images && discs.set_image_index && discs.set_eject_state ? discs.get_num_images() : 0; }

/* The game went on from a saved moment, and that may have been on the second disc. */
static void disc_restore(void)
{
    char p[512];
    size_t n;
    save_path(game, "disc", p);
    char *d = (char *)file_read(p, &n, 16);
    unsigned want = d ? atoi(d) : 0;
    free(d);
    if (want < 2 || want > disc_count()) return;
    discs.set_eject_state(true);
    discs.set_image_index(want - 1);
    discs.set_eject_state(false);
    printf("%s: disc %u\n", game->id, want);
}

/* Opens the lid with the next disc in. Returns its number, 0 if there is only one. */
static unsigned disc_next(void)
{
    char p[512], s[16];
    unsigned n = disc_count(), at;
    if (n < 2) return 0;
    at = (discs.get_image_index() + 1) % n;
    discs.set_eject_state(true);
    discs.set_image_index(at);
    save_path(game, "disc", p);
    file_save_plain(p, s, snprintf(s, sizeof s, "%u\n", at + 1));
    return at + 1;
}

/* ---- the game's own process ---- */
static void hud(int left, long long volume_until, unsigned disc)
{
    char s[64];
    if (plat_ms() < volume_until) screen_volume(state.volume);
    if (disc) {
        snprintf(s, sizeof s, "Disc %u", disc);
        int w = ui_text_width(s, 34) + 48;
        ui_box((W - w) / 2, H / 2 - 28, w, 56, 28, C_SUN, 235);
        ui_text(W / 2, H / 2 - 20, s, 34, C_INK, 0, 0);
    }
    int over = 0;
    if (left <= 60) snprintf(s, sizeof s, "%d", left), over = 1;
    else if (left <= 300 && left > 294) snprintf(s, sizeof s, "5 more minutes!"), over = 1;
    if (over) {
        int w = ui_text_width(s, 28) + 36;
        ui_box(W - w - 12, 12, w, 44, 22, left <= 60 ? C_RED : C_SUN, 235);
        ui_text(W - w / 2 - 12, 18, s, 28, left <= 60 ? C_WHITE : C_INK, 0, 0);
    }
}

static GameEnd leave(GameEnd e, const Px *last)
{
    memcpy(fb, last, sizeof fb);
    alarm(60);
    plat_audio_close();
    game_snapshot(game);
    trap(false);
    if (disc_count()) discs.set_eject_state(false);
    progress_save(false);
    state_save(false);
    if (game->sys->own_saves) { core.unload(); sync(); }        /* now it writes them */
    return e;
}

/* Some emulators only take files, and name their saves after them. */
static bool unpack(const void *data, size_t size, const char *ext, char path[512])
{
    const char *name = strrchr(game->id, '/');
    char dir[256];
    snprintf(dir, sizeof dir, "%s/game", tmp_dir());
    mkdir(dir, 0755);
    DIR *d = opendir(dir);                 /* this is memory: only one at a time */
    for (struct dirent *e; d && (e = readdir(d));) {
        snprintf(path, 512, "%s/%s", dir, e->d_name);
        if (e->d_name[0] != '.') unlink(path);
    }
    if (d) closedir(d);
    name = name ? name + 1 : game->id;
    snprintf(path, 512, "%s/%.*s.%s", dir, (int)(strrchr(name, '.') - name), name, ext);
    return !data || file_save_plain(path, data, size);
}

/* The game in the emulator, just switched on */
static bool insert(void)
{
    const System *sys = game->sys;
    char ext[8], path[512], missing[64];
    size_t size = 0;
    struct retro_system_info si = {0};
    struct retro_game_info gi = {0};

    if (!bios_ready(sys, missing)) { printf("%s: there is no %s in BIOS\n", game->id, missing); return false; }
    if (!core_open(sys->core)) return false;
    core.system_info(&si);
    if (sys->disc) game_path(game, path);
    else if (!game_built_in(game)) {
        gi.data = game_load(game, &size, ext, path);
        gi.size = size;
        if (!gi.data) { printf("%s: can't read it\n", game->id); return false; }
        if (!path[0] && !unpack(si.need_fullpath ? gi.data : NULL, size, ext, path)) return false;      /* came out of a zip */
    }
    gi.path = path;
    if (!core.load(game_built_in(game) ? NULL : &gi)) { printf("%s: the emulator said no\n", game->id); return false; }
    core.av_info(&av);
    if (!gpu_start(av.geometry.max_width, av.geometry.max_height)) return false;
    want_aspect = game->sys->aspect;
    core.port_device(0, RETRO_DEVICE_JOYPAD);
    printf("%s: %ux%u %.2f fps %.0f Hz\n", game->id, av.geometry.base_width, av.geometry.base_height,
           av.timing.fps, av.timing.sample_rate);
    if (av.timing.fps < 1) av.timing.fps = 60;
    return true;
}

static GameEnd play(void)
{
    static Px clean[W * H];                /* the last picture without anything drawn over it */
    if (game->sys->own_saves) saves_folder(game, saves_dir);
    if (!insert()) return GAME_BROKEN;
    sram_load();
    disc_restore();
    if (gpu_used()) { core.run(); in_n = 0; }          /* it only gets everything ready now, and can't go on before that */
    progress_load();
    sound_on = sound_open();

    long long last = plat_ms(), next_frame = last * 1000, volume_until = 0, next_check = 0;
    long long next_sram = last + 10000, next_state = last + SNAPSHOT_EVERY, next_usage = last + 30000;
    long long disc_until = 0;
    unsigned disc = 0;
    int frames = 0, ms_played = 0, left = UNLIMITED, lid = 0;
    unsigned swallow = ~0u;                /* buttons still down from before don't count */
    ui_clear(0, 0);
    memcpy(clean, fb, sizeof fb);

    for (;;) {
        alarm(STUCK_AFTER);
        unsigned k = plat_poll();
        swallow &= keys_held;
        pad = keys_held & ~swallow;
        if (game->sys->n64) pad &= ~keys_stick;            /* it has a stick of its own */
        if (volume_keys(k)) volume_until = plat_ms() + 1500;
        if ((k & NEXT_DISC) && (pad & NEXT_DISC) == NEXT_DISC && (disc = disc_next())) {
            lid = LID_OPEN;
            disc_until = plat_ms() + 2500;
            swallow = ~0u;
            pad = 0;
        }
        if (lid && !--lid) discs.set_eject_state(false);

        if (k & K_MENU) return leave(GAME_HOME, clean);
        if (k & K_POWER) {
            memcpy(fb, clean, sizeof fb);
            plat_audio_close();
            progress_save(true);
            alarm(0);
            if (!nap()) return leave(GAME_POWER_OFF, clean);
            sound_on = sound_open();
            swallow = ~0u;
            last = plat_ms();
            next_frame = last * 1000;
            next_check = 0;
            continue;
        }

        drew = false;
        core.run();
        if (drew) memcpy(clean, fb, sizeof fb);
        else memcpy(fb, clean, sizeof fb);
        hud(left, volume_until, plat_ms() < disc_until ? disc : 0);
        plat_present(false);
        play_sound();
        if (!sound_on) {                   /* nothing to pace us, so use the clock */
            next_frame += (long long)(1000000 / av.timing.fps);
            long long wait = next_frame / 1000 - plat_ms();
            if (wait > 0) plat_sleep(wait); else if (wait < -200) next_frame = plat_ms() * 1000;
        }
        if (++frames == 180) trap(false);

        long long now = plat_ms();
        ms_played += now - last > 1000 ? 1000 : now - last;
        last = now;
        state.usage.used_sec += ms_played / 1000;
        ms_played %= 1000;
        if (now >= next_check) {
            Now n;
            next_check = now + 500;
            plat_now(&n);
            policy_roll_day(&state.usage, &n);
            left = policy_remaining(&settings.limits, &state.usage, &n, NULL);
            if (left <= 0) return leave(GAME_TIME_UP, clean);
            if (battery_empty()) return leave(GAME_LOW_BATTERY, clean);
        }
        if (now >= next_usage) { state_save(true); next_usage = now + 30000; }
        else if (now >= next_sram) { sram_save(true); next_sram = now + 10000; }
        else if (now >= next_state && frames > 180) { progress_save(true); next_state = now + SNAPSHOT_EVERY; }
    }
}

GameEnd game_play(const Game *g)
{
    int st;
    file_wait();
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) return GAME_BROKEN;
    if (pid == 0) {
        game = g;
        GameEnd e = play();
        file_wait();
        fflush(stdout);
        _exit(e);                          /* the emulator's own clean-up has nothing to add */
    }
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    plat_keys_resync();
    state_load();                          /* the game process kept the time */
    if (WIFEXITED(st) && WEXITSTATUS(st) <= GAME_BROKEN) return WEXITSTATUS(st);
    printf("%s: stopped by signal %d\n", g->id, WIFSIGNALED(st) ? WTERMSIG(st) : 0);
    return GAME_BROKEN;
}

/* ---- pictures for games without one ---- */
static pid_t photographer;

/* Called twice a second. Many games start to play by themselves after a while, and the title is then
 * caught sliding away. So: the last picture that is nearly the same as the one before it. */
static bool stood_still(Px *still)
{
    static Px before[W * H];
    int moved = 0, plain = 0;
    for (int i = 0; i < W * H; i++) {
        moved += fb[i] != before[i];
        plain += fb[i] == fb[W * H / 2 + W / 2];
    }
    memcpy(before, fb, sizeof before);
    if (moved > W * H / 50 || plain == W * H) return false;        /* a blinking coin is fine, an empty screen isn't */
    memcpy(still, fb, sizeof before);
    return true;
}

static Photo take_photo(pid_t launcher, int w, int h)
{
    alarm(PHOTO_AFTER * 6);
    nice(19);                              /* the shelf comes first */
    if (game_picture(game, w, h).px) return PHOTO_NOT_NEEDED;
    if (!insert()) return PHOTO_FAILED;
    ui_clear(0, 0);
    drew = false;
    long long start = plat_ms();
    static Px still[W * H];
    int frames = (int)(PHOTO_AFTER * av.timing.fps), half = (int)(av.timing.fps / 2), from = 0;
    if (half < 1) half = 1;
    for (int i = 1; i <= frames; i++) {
        core.run();
        in_n = 0;                          /* nobody listens */
        if (i % half == 0 && stood_still(still)) from = i;
        while (plat_ms() < start + (long long)(i * 1000 / av.timing.fps)) {
            if (getppid() != launcher) return PHOTO_FAILED;
            usleep(2000);
        }
    }
    if (!drew || getppid() != launcher) return PHOTO_FAILED;
    if (from) memcpy(fb, still, sizeof fb);            /* never still: as it is now */
    game_snapshot(game);
    printf("%s: took its picture after %lld ms, from %d ms\n", game->id, plat_ms() - start,
           (int)((from ? from : frames) * 1000 / av.timing.fps));
    return PHOTO_TAKEN;
}

void photo_start(const Game *g, int w, int h)
{
    pid_t launcher = getpid();
    photo_stop();
    fflush(stdout);
    photographer = fork();
    if (photographer) return;
    game = g;
    Photo p = take_photo(launcher, w, h);
    fflush(stdout);
    _exit(p);
}

Photo photo_check(void)
{
    int st;
    if (photographer <= 0) return PHOTO_FAILED;
    pid_t r = waitpid(photographer, &st, WNOHANG);
    if (r == 0 || (r < 0 && errno == EINTR)) return PHOTO_BUSY;
    photographer = 0;
    return r > 0 && WIFEXITED(st) && WEXITSTATUS(st) < PHOTO_FAILED ? (Photo)WEXITSTATUS(st) : PHOTO_FAILED;
}

void photo_stop(void)
{
    if (photographer <= 0) return;
    kill(photographer, SIGKILL);
    while (waitpid(photographer, NULL, 0) < 0 && errno == EINTR) {}
    photographer = 0;
}
