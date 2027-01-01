#define _GNU_SOURCE
#include "plat.h"
#include "ui.h"
#include <alsa/asoundlib.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/rtc.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

/* ---- time ---- */
long long plat_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}

void plat_sleep(int ms) { usleep(ms * 1000); }

/* ---- small sysfs helpers ---- */
static bool read_str(const char *path, char *buf, size_t n)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    ssize_t r = read(fd, buf, n - 1);
    close(fd);
    if (r <= 0) return false;
    buf[r] = 0;
    buf[strcspn(buf, "\n")] = 0;
    return true;
}

static int read_int(const char *path, int dflt)
{
    char b[32];
    return read_str(path, b, sizeof b) ? atoi(b) : dflt;
}

static void write_int(const char *path, int v)
{
    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return;
    if (dprintf(fd, "%d", v) < 0) perror(path);
    close(fd);
}

/* ---- screen: two DRM "dumb" buffers, no GPU needed ---- */
static int drm = -1;
static uint32_t crtc, conn;
static drmModeModeInfo mode;
static struct { uint32_t id, pitch; uint8_t *map; } buf[2];
/* Shared with the game process, so both agree on which buffer is visible. */
static struct { int front; bool pending; } *scr;

static bool add_buffer(int i)
{
    struct drm_mode_create_dumb c = { .width = mode.hdisplay, .height = mode.vdisplay, .bpp = 32 };
    if (drmIoctl(drm, DRM_IOCTL_MODE_CREATE_DUMB, &c)) return false;
    if (drmModeAddFB(drm, c.width, c.height, 24, 32, c.pitch, c.handle, &buf[i].id)) return false;
    struct drm_mode_map_dumb m = { .handle = c.handle };
    if (drmIoctl(drm, DRM_IOCTL_MODE_MAP_DUMB, &m)) return false;
    buf[i].map = mmap(NULL, c.size, PROT_READ | PROT_WRITE, MAP_SHARED, drm, m.offset);
    if (buf[i].map == MAP_FAILED) return false;
    memset(buf[i].map, 0, c.size);
    buf[i].pitch = c.pitch;
    return true;
}

static bool use_connector(drmModeRes *res, drmModeConnector *c)
{
    mode = c->modes[0];
    for (int i = 0; i < c->count_modes; i++)
        if (c->modes[i].hdisplay == W && c->modes[i].vdisplay == H) { mode = c->modes[i]; break; }
    if (mode.hdisplay < W || mode.vdisplay < H) return false;
    for (int e = 0; e < c->count_encoders; e++) {
        drmModeEncoder *enc = drmModeGetEncoder(drm, c->encoders[e]);
        if (!enc) continue;
        uint32_t can = enc->possible_crtcs;
        drmModeFreeEncoder(enc);
        for (int i = 0; i < res->count_crtcs; i++) {
            if (!(can & 1u << i)) continue;
            conn = c->connector_id;
            crtc = res->crtcs[i];
            return true;
        }
    }
    return false;
}

static bool screen_open_card(const char *path)
{
    drm = open(path, O_RDWR | O_CLOEXEC);
    if (drm < 0) return false;
    drmModeRes *res = drmModeGetResources(drm);
    bool ok = false;
    for (int pass = 0; res && pass < 2 && !ok; pass++)      /* the built-in panel first, then HDMI */
        for (int i = 0; i < res->count_connectors && !ok; i++) {
            drmModeConnector *c = drmModeGetConnector(drm, res->connectors[i]);
            if (!c) continue;
            bool hdmi = c->connector_type == DRM_MODE_CONNECTOR_HDMIA;
            if (c->connection != DRM_MODE_DISCONNECTED && c->count_modes && hdmi == (pass == 1))
                ok = use_connector(res, c);
            drmModeFreeConnector(c);
        }
    if (res) drmModeFreeResources(res);
    ok = ok && add_buffer(0) && add_buffer(1)
        && !drmModeSetCrtc(drm, crtc, buf[0].id, 0, 0, &conn, 1, &mode);
    if (ok) {
        printf("screen: %s %dx%d\n", path, mode.hdisplay, mode.vdisplay);
        return true;
    }
    close(drm);
    drm = -1;
    return false;
}

static bool screen_open(void)
{
    scr = mmap(NULL, sizeof *scr, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (scr == MAP_FAILED) return false;
    for (int tries = 0; tries < 500; tries++) {
        for (int i = 0; i < 4; i++) {
            char p[32];
            snprintf(p, sizeof p, "/dev/dri/card%d", i);
            if (access(p, F_OK) == 0 && screen_open_card(p)) return true;
        }
        plat_sleep(10);
    }
    return false;
}

static void flipped(int fd, unsigned seq, unsigned s, unsigned us, void *data)
{
    (void)fd; (void)seq; (void)s; (void)us; (void)data;
    scr->pending = false;
}

static void drain_flip(int timeout)
{
    struct pollfd p = { .fd = drm, .events = POLLIN };
    drmEventContext ev = { .version = 2, .page_flip_handler = flipped };
    while (scr->pending) {
        if (poll(&p, 1, timeout) <= 0) {
            if (timeout) scr->pending = false;     /* the event is lost: carry on */
            return;
        }
        drmHandleEvent(drm, &ev);
    }
}

void plat_present(bool wait)
{
    drain_flip(wait ? 100 : 0);
    if (scr->pending) return;
    int back = !scr->front;
    uint8_t *dst = buf[back].map + (mode.vdisplay - H) / 2 * buf[back].pitch + (mode.hdisplay - W) / 2 * 4;
    for (int y = 0; y < H; y++) memcpy(dst + y * buf[back].pitch, fb + y * W, W * 4);
    if (drmModePageFlip(drm, crtc, buf[back].id, DRM_MODE_PAGE_FLIP_EVENT, NULL) == 0) {
        scr->pending = true;
    } else if (drmModeSetCrtc(drm, crtc, buf[back].id, 0, 0, &conn, 1, &mode)) {
        plat_sleep(16);
        return;
    }
    scr->front = back;
    if (wait) drain_flip(100);
}

/* ---- backlight ---- */
static char bl_dir[300];
static int bl_percent = 70;
static bool bl_on = true;

static void bl_apply(void)
{
    char p[340];
    if (!bl_dir[0]) return;
    snprintf(p, sizeof p, "%s/max_brightness", bl_dir);
    int max = read_int(p, 100), v = bl_on ? max * bl_percent / 100 : 0;
    if (bl_on && v < 1) v = 1;
    snprintf(p, sizeof p, "%s/bl_power", bl_dir);
    write_int(p, bl_on ? 0 : 4);
    snprintf(p, sizeof p, "%s/brightness", bl_dir);
    write_int(p, v);
}

void plat_screen(bool on) { bl_on = on; bl_apply(); }
void plat_brightness(int percent) { bl_percent = percent; bl_apply(); }

static bool first_in(const char *dir, char *out, size_t n)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    bool ok = false;
    while (d && (e = readdir(d)))
        if (e->d_name[0] != '.') { snprintf(out, n, "%s/%s", dir, e->d_name); ok = true; break; }
    if (d) closedir(d);
    return ok;
}

/* ---- buttons ---- */
#define MAX_DEV 16
static struct { int fd, num; unsigned held; int lo[2], hi[2]; } dev[MAX_DEV];
static int ndev;
static bool headphones;
static void sound_route(void);
unsigned keys_held;

static const struct { int code; unsigned key; } keymap[] = {
    { BTN_DPAD_UP, K_UP }, { BTN_DPAD_DOWN, K_DOWN }, { BTN_DPAD_LEFT, K_LEFT }, { BTN_DPAD_RIGHT, K_RIGHT },
    { BTN_EAST, K_A }, { BTN_SOUTH, K_B }, { BTN_NORTH, K_X }, { BTN_WEST, K_Y },
    { BTN_TL, K_L1 }, { BTN_TR, K_R1 }, { BTN_TL2, K_L2 }, { BTN_TR2, K_R2 },
    { BTN_START, K_START }, { BTN_SELECT, K_SELECT }, { BTN_MODE, K_MENU },
    { KEY_VOLUMEUP, K_VOLUP }, { KEY_VOLUMEDOWN, K_VOLDN }, { KEY_POWER, K_POWER },
    /* a USB keyboard, or the emulator the image is tested in */
    { KEY_UP, K_UP }, { KEY_DOWN, K_DOWN }, { KEY_LEFT, K_LEFT }, { KEY_RIGHT, K_RIGHT },
    { KEY_X, K_A }, { KEY_Z, K_B }, { KEY_S, K_X }, { KEY_A, K_Y }, { KEY_Q, K_L1 }, { KEY_W, K_R1 },
    { KEY_ENTER, K_START }, { KEY_RIGHTSHIFT, K_SELECT }, { KEY_ESC, K_MENU },
};

static void scan_devices(void)
{
    for (int n = 0; n < 32 && ndev < MAX_DEV; n++) {
        char p[40];
        bool have = false;
        for (int i = 0; i < ndev; i++) have |= dev[i].num == n;
        snprintf(p, sizeof p, "/dev/input/event%d", n);
        int fd = have ? -1 : open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        char name[64] = "?";
        ioctl(fd, EVIOCGNAME(sizeof name), name);
        printf("buttons: %s \"%s\"\n", p, name);
        dev[ndev].fd = fd;
        dev[ndev].num = n;
        dev[ndev].held = 0;
        for (int a = 0; a < 2; a++) {
            struct input_absinfo ai;
            bool ok = ioctl(fd, EVIOCGABS(ABS_X + a), &ai) == 0 && ai.maximum > ai.minimum;
            int mid = ok ? (ai.maximum + ai.minimum) / 2 : 0, reach = ok ? (ai.maximum - ai.minimum) / 4 : 0;
            dev[ndev].lo[a] = mid - reach;
            dev[ndev].hi[a] = mid + reach;
        }
        unsigned char sw[SW_MAX / 8 + 1] = {0};
        if (ioctl(fd, EVIOCGSW(sizeof sw), sw) >= 0 && sw[SW_HEADPHONE_INSERT / 8] >> SW_HEADPHONE_INSERT % 8 & 1) {
            printf("headphones: in\n");
            headphones = true;
        }
        ndev++;
    }
}

static unsigned stick[MAX_DEV];

static void stick_moved(int i, int a, int value)
{
    unsigned neg = a ? K_UP : K_LEFT, pos = a ? K_DOWN : K_RIGHT;
    if (dev[i].hi[a] == dev[i].lo[a]) return;
    stick[i] &= ~(neg | pos);
    if (value < dev[i].lo[a]) stick[i] |= neg;
    if (value > dev[i].hi[a]) stick[i] |= pos;
}

static void resync(int i)
{
    unsigned char down[KEY_MAX / 8 + 1] = {0};
    struct input_absinfo ai;
    if (ioctl(dev[i].fd, EVIOCGKEY(sizeof down), down) < 0) return;
    dev[i].held = 0;
    for (size_t k = 0; k < sizeof keymap / sizeof *keymap; k++)
        if (down[keymap[k].code / 8] >> keymap[k].code % 8 & 1) dev[i].held |= keymap[k].key;
    for (int a = 0; a < 2; a++)
        if (ioctl(dev[i].fd, EVIOCGABS(ABS_X + a), &ai) == 0) stick_moved(i, a, ai.value);
}

void plat_keys_resync(void)
{
    keys_held = 0;
    for (int i = 0; i < ndev; i++) { resync(i); keys_held |= dev[i].held | stick[i]; }
}

unsigned plat_poll(void)
{
    static long long next_scan;
    unsigned before = keys_held, tapped = 0;
    if (plat_ms() >= next_scan) {      /* often at first: the buttons may still be on their way */
        scan_devices();
        next_scan = plat_ms() + (plat_ms() < 20000 ? 150 : 2000);
    }
    keys_held = 0;
    for (int i = 0; i < ndev; i++) {
        struct input_event e;
        ssize_t r;
        while ((r = read(dev[i].fd, &e, sizeof e)) == sizeof e) {
            if (e.type == EV_KEY && e.value != 2) {
                for (size_t k = 0; k < sizeof keymap / sizeof *keymap; k++) {
                    if (keymap[k].code != e.code) continue;
                    if (e.value) { dev[i].held |= keymap[k].key; tapped |= keymap[k].key; }
                    else dev[i].held &= ~keymap[k].key;
                }
            } else if (e.type == EV_ABS && (e.code == ABS_X || e.code == ABS_Y)) {
                stick_moved(i, e.code - ABS_X, e.value);
            } else if (e.type == EV_SW && e.code == SW_HEADPHONE_INSERT) {
                headphones = e.value;
                printf("headphones: %s\n", headphones ? "in" : "out");
                sound_route();
            } else if (e.type == EV_SYN && e.code == SYN_DROPPED) resync(i);
        }
        if (r < 0 && errno == ENODEV) {
            close(dev[i].fd);
            ndev--;
            dev[i] = dev[ndev];
            stick[i] = stick[ndev];
            stick[ndev] = 0;
            i--;
            continue;
        }
        keys_held |= dev[i].held | stick[i];
    }
    return (keys_held | tapped) & ~before;
}

/* ---- sound ---- */
static snd_pcm_t *pcm;

static void mixer_setup(void)
{
    snd_mixer_t *m;
    if (snd_mixer_open(&m, 0) < 0) return;
    if (snd_mixer_attach(m, "hw:0") == 0 && snd_mixer_selem_register(m, NULL, NULL) == 0 && snd_mixer_load(m) == 0)
        for (snd_mixer_elem_t *e = snd_mixer_first_elem(m); e; e = snd_mixer_elem_next(e)) {
            const char *n = snd_mixer_selem_get_name(e);
            int pct = !strcmp(n, "DAC") || !strcmp(n, "Master") ? 100 : !strcmp(n, "Line Out") ? 85 : -1;
            if (pct < 0) continue;
            long lo, hi;
            if (snd_mixer_selem_has_playback_volume(e) && !snd_mixer_selem_get_playback_volume_range(e, &lo, &hi))
                snd_mixer_selem_set_playback_volume_all(e, lo + (hi - lo) * pct / 100);
            if (snd_mixer_selem_has_playback_switch(e)) snd_mixer_selem_set_playback_switch_all(e, 1);
        }
    snd_mixer_close(m);
}

/* The RG35XX Pro's kernel switches the speaker with the headphone jack. The R36S has one output for both,
 * which has to be told where to go. Its names are the chip's: the speaker hangs on "HP" (0), the jack on "SPK" (1). */
static void sound_route(void)
{
    snd_ctl_t *c;
    snd_ctl_elem_value_t *v;
    if (snd_ctl_open(&c, "hw:0", 0) < 0) return;
    snd_ctl_elem_value_alloca(&v);
    snd_ctl_elem_value_set_interface(v, SND_CTL_ELEM_IFACE_MIXER);
    snd_ctl_elem_value_set_name(v, "Playback Mux");
    if (snd_ctl_elem_read(c, v) >= 0) {                     /* the others don't have it */
        snd_ctl_elem_value_set_enumerated(v, 0, headphones);
        int err = snd_ctl_elem_write(c, v);
        if (err < 0) printf("sound: can't switch to the %s: %s\n", headphones ? "headphones" : "speaker", snd_strerror(err));
    }
    snd_ctl_close(c);
}

bool plat_audio_open(void)
{
    mixer_setup();
    sound_route();
    int err = snd_pcm_open(&pcm, "plughw:0,0", SND_PCM_STREAM_PLAYBACK, 0);
    if (!err) err = snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, AUDIO_RATE, 1, 64000);
    if (err < 0) {
        printf("sound: %s\n", snd_strerror(err));
        plat_audio_close();
        return false;
    }
    return true;
}

bool plat_audio_write(const int16_t *lr, size_t frames)
{
    while (pcm && frames) {
        snd_pcm_sframes_t n = snd_pcm_writei(pcm, lr, frames);
        if (n < 0 && snd_pcm_recover(pcm, n, 1) < 0) {
            printf("sound: %s\n", snd_strerror(n));
            plat_audio_close();
        } else if (n > 0) {
            lr += n * 2;
            frames -= n;
        }
    }
    return pcm != NULL;
}

void plat_audio_close(void)
{
    if (pcm) snd_pcm_close(pcm);
    pcm = NULL;
}

/* ---- battery ---- */
int plat_battery(bool *charging)
{
    static char dir[300];
    static bool looked;
    char p[340], s[32];
    if (!looked) {
        looked = true;
        DIR *d = opendir("/sys/class/power_supply");
        struct dirent *e;
        while (d && (e = readdir(d))) {
            snprintf(p, sizeof p, "/sys/class/power_supply/%s/type", e->d_name);
            if (read_str(p, s, sizeof s) && !strcmp(s, "Battery"))
                snprintf(dir, sizeof dir, "/sys/class/power_supply/%s", e->d_name);
        }
        if (d) closedir(d);
    }
    *charging = false;
    if (!dir[0]) return -1;
    snprintf(p, sizeof p, "%s/status", dir);
    if (read_str(p, s, sizeof s)) *charging = !strcmp(s, "Charging") || !strcmp(s, "Full");
    snprintf(p, sizeof p, "%s/capacity", dir);
    return read_int(p, -1);
}

/* ---- the second card, or the system, as a USB drive ---- */
#define SECOND_CARD "/usr/lib/kidgloves/second-card "
#define GADGET "/sys/kernel/config/usb_gadget/kidgloves/"

static int run(const char *cmd)
{
    int st = system(cmd);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

ShareStart plat_share_start(bool system)
{
    int st = run(system ? SECOND_CARD "share-system" : SECOND_CARD "share");
    return st == 0 ? SHARE_OK : st == 1 ? SHARE_NO_CARD : SHARE_FAILED;
}

Share plat_share_state(void)
{
    static char last[32];
    char udc[64], p[128], s[256];
    /* Ejecting takes the card out of the drive, as far as the computer is concerned. */
    if (!read_str(GADGET "functions/mass_storage.0/lun.0/file", s, sizeof s) || !s[0]) return SHARE_EJECTED;
    if (!read_str(GADGET "UDC", udc, sizeof udc)) return SHARE_WAITING;
    snprintf(p, sizeof p, "/sys/class/udc/%s/state", udc);
    if (!read_str(p, s, sizeof last)) return SHARE_WAITING;
    if (strcmp(s, last)) printf("USB: %s\n", s);                /* for the log */
    snprintf(last, sizeof last, "%s", s);
    return !strcmp(s, "configured") ? SHARE_CONNECTED : SHARE_WAITING;
}

bool plat_share_stop(void) { return run(SECOND_CARD "unshare") == 0; }

/* ---- clock. Local time is kept as if it were UTC: there is no time zone. ---- */
#define CLOCK_OK 1767225600LL      /* 2026-01-01: anything earlier was never set */

static int rtc_open(void)
{
    /* The device tree makes rtc0 the battery-backed one. */
    return open("/dev/rtc0", O_RDWR | O_CLOEXEC);
}

static void clock_load(void)
{
    struct rtc_time r;
    int fd = rtc_open();
    if (fd < 0) return;
    if (ioctl(fd, RTC_RD_TIME, &r) == 0) {
        struct tm t = { .tm_sec = r.tm_sec, .tm_min = r.tm_min, .tm_hour = r.tm_hour,
                        .tm_mday = r.tm_mday, .tm_mon = r.tm_mon, .tm_year = r.tm_year };
        struct timeval tv = { .tv_sec = timegm(&t) };
        settimeofday(&tv, NULL);
    }
    close(fd);
}

static bool clock_was_set;

void plat_now(Now *n)
{
    struct tm t;
    time_t now = time(NULL);
    gmtime_r(&now, &t);
    n->epoch = now;
    n->day = (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
    n->minute = t.tm_hour * 60 + t.tm_min;
    n->second = t.tm_sec;
    n->valid = clock_was_set;
}

void plat_set_clock(int y, int mo, int d, int h, int mi)
{
    struct tm t = { .tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi };
    struct timeval tv = { .tv_sec = timegm(&t) };
    settimeofday(&tv, NULL);
    clock_was_set = true;
    struct rtc_time r = { .tm_min = mi, .tm_hour = h, .tm_mday = d, .tm_mon = mo - 1, .tm_year = y - 1900 };
    int fd = rtc_open();
    if (fd < 0 || ioctl(fd, RTC_SET_TIME, &r)) perror("rtc");
    if (fd >= 0) close(fd);
}

void plat_clock_not_before(long long epoch)
{
    if (time(NULL) >= epoch) return;
    /* A little behind is just the clock chip drifting. A lot means it lost power: go on
     * from the last time we knew, but don't trust it. */
    if (epoch - time(NULL) > CLOCK_SLACK) clock_was_set = false;
    struct timeval tv = { .tv_sec = epoch };
    settimeofday(&tv, NULL);
}

bool plat_init(void)
{
    clock_load();
    clock_was_set = time(NULL) >= CLOCK_OK;
    first_in("/sys/class/backlight", bl_dir, sizeof bl_dir);
    scan_devices();
    if (!screen_open()) { printf("screen: none found\n"); return false; }
    return true;
}
