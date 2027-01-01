#define _GNU_SOURCE
#include "store.h"
#include "plat.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <zlib.h>

#define MAX_ROM (128u << 20)              /* the biggest Neo Geo games are close to 100 MB */
#define ZIP_END (1u << 20)                 /* where a zip lists its contents: at the very end */

Settings settings;
State state;
Game *games;
int ngames;
bool gloves_off;
static char root[200];
static char second[200];                   /* the second card. Empty: none */

/* Games can be anywhere on a card. Their ids leave out the folder Games, so a game keeps its saves when it
 * moves from there to the same folder outside, or to the other card. */
#define PLACES 4
static const char *place(int i)
{
    static char p[PLACES][220];
    snprintf(p[i], sizeof p[i], "%s%s", i < 2 ? root : second, i % 2 ? "" : "/Games");
    return p[i];
}

#define TV (4.f / 3)
static const System systems[] = {
    /* Nintendo */
    { "Game Boy", "GB", "gambatte", "gb", .folders = "gameboy" },
    { "Game Boy Color", "GBC", "gambatte", "gbc" },
    { "Game Boy Advance", "GBA", "mgba", "gba" },
    { "Virtual Boy", "VB", "mednafen_vb", "vb vboy" },
    { "NES", "NES", "fceumm", "nes unf unif", TV, "nintendo famicom fc" },
    { "Famicom Disk System", "FDS", "fceumm", "fds", TV, .needs = "disksys.rom" },
    { "Super Nintendo", "SNES", "snes9x", "sfc smc", TV, "supernes superfamicom sfc" },
    /* Sega */
    { "SG-1000", "SG", "genesis_plus_gx", "sg", TV },
    { "Master System", "SMS", "genesis_plus_gx", "sms", TV, "segamastersystem" },
    { "Game Gear", "GG", "genesis_plus_gx", "gg", .folders = "segagamegear" },
    { "Mega Drive", "MD", "genesis_plus_gx", "md gen smd", TV, "segamegadrive genesis segagenesis", .loose = true },
    { "Mega CD", "MCD", "genesis_plus_gx", "", TV, "segacd segamegacd scd", "bios_CD_U.bin|bios_CD_E.bin|bios_CD_J.bin",
      DISC_MCD, .own_saves = true },
    { "32X", "32X", "picodrive", "32x", TV, "sega32x genesis32x megadrive32x" },
    /* Sony */
    { "PlayStation", "PS1", "pcsx_rearmed", "pbp", TV, "playstation1 psx psone sonyplaystation", .disc = DISC_PS1 },
    /* NEC */
    { "PC Engine", "PCE", "mednafen_pce_fast", "pce", TV, "turbografx16 turbografx tg16" },
    { "PC Engine CD", "PCECD", "mednafen_pce_fast", "", TV, "turbografxcd turbografx16cd turbocd tgcd tg16cd", "syscard3.pce", DISC_PCE },
    /* SNK */
    { "Neo Geo", "NEO", "geolith", "neo", TV, "neogeoaes neogeomvs", "aes.zip|neogeo.zip", .own_saves = true },
    { "Neo Geo CD", "NEOCD", "geolith", "", TV, "ngcd neogeocdz", "neocdz.zip", DISC_NEO, .own_saves = true },
    { "Neo Geo Pocket", "NGP", "mednafen_ngp", "ngp ngc ngpc npc", .folders = "neogeopocketcolor ngpc", .own_saves = true },
    /* Atari */
    { "Atari 2600", "2600", "stella2014", "a26", TV, "atarivcs a2600", .loose = true },
    { "Atari 5200", "5200", "a5200", "a52", TV, "a5200", .loose = true },
    { "Atari 7800", "7800", "prosystem", "a78", TV, "a7800", .loose = true },
    { "Lynx", "LYNX", "handy", "lnx lyx", .folders = "atarilynx", .own_saves = true },
    /* Others */
    { "WonderSwan", "WS", "mednafen_wswan", "ws wsc", .folders = "wonderswancolor wsc" },
    { "ColecoVision", "COLECO", "gearcoleco", "col cv", TV, "coleco", "colecovision.rom|coleco.rom", .loose = true },
    { "Intellivision", "INTV", "freeintv", "int", TV, "mattelintellivision", "exec.bin grom.bin", .loose = true },
    { "Odyssey 2", "O2", "o2em", "", TV, "odyssey2 magnavoxodyssey2 videopac philipsvideopac", "o2rom.bin", .loose = true },
    { "Vectrex", "VEC", "vecx", "vec", 3.f / 4, .loose = true },
};
static const System builtin = { "Built in", "", "2048", "", 0 };
#define NSYS (sizeof systems / sizeof *systems)

/* Is this word, n long, one of those in the list? */
static bool listed(const char *list, const char *word, size_t n)
{
    for (const char *p = list; p && *p; p += strspn(p, " ")) {
        size_t k = strcspn(p, " ");
        if (k == n && !strncasecmp(p, word, n)) return true;
        p += k;
    }
    return false;
}

/* The console a game's folder is named after, the innermost first: "Atari 2600/Space/Rocks.bin" */
static const System *system_of_folder(const char *id)
{
    const char *end = strrchr(id, '/');
    while (end) {
        const char *start = end;
        char k[64];
        size_t n = 0;
        while (start > id && start[-1] != '/') start--;
        for (const char *p = start; p < end && n < sizeof k; p++) if (isalnum((unsigned char)*p)) k[n++] = tolower((unsigned char)*p);
        for (size_t i = 0; n && n < sizeof k && i < NSYS; i++) {
            const char *own[] = { systems[i].label, systems[i].mark };
            for (int j = 0; j < 2; j++) {              /* "Atari 2600" as "atari2600" */
                size_t m = 0;
                const char *p = own[j];
                for (; *p; p++) if (isalnum((unsigned char)*p) && (m >= n || tolower((unsigned char)*p) != k[m++])) break;
                if (!*p && m == n) return &systems[i];
            }
            if (listed(systems[i].folders, k, n)) return &systems[i];
        }
        end = start > id ? start - 1 : NULL;
    }
    return NULL;
}

/* file: the name that counts, which may be one inside a zip. id: where it is, for the folder's name */
static const System *system_for(const char *file, const char *id)
{
    const char *dot = strrchr(file, '.');
    if (!dot || !dot[1]) return NULL;
    for (size_t i = 0; i < NSYS; i++) if (listed(systems[i].exts, dot + 1, strlen(dot + 1))) return &systems[i];
    const System *s = !strcasecmp(dot, ".bin") || !strcasecmp(dot, ".rom") ? system_of_folder(id) : NULL;
    return s && s->loose ? s : NULL;
}

/* A disc usually says itself what it is for. A .chd doesn't, so its folder has to; without one it is a PlayStation game. */
static const System *system_for_disc(const char *path, const char *id)
{
    Disc d = disc_kind(path);
    if (d == DISC_CANT_TELL || d == DISC_OTHER) {
        const System *s = system_of_folder(id);
        if (s && s->disc) return s;
        if (d == DISC_OTHER) return NULL;
        d = DISC_PS1;
    }
    for (size_t i = 0; i < NSYS; i++) if (systems[i].disc == d) return &systems[i];
    return NULL;
}

/* ---- files ---- */
static pid_t writer;

void file_wait(void)
{
    if (writer > 0) while (waitpid(writer, NULL, 0) < 0 && errno == EINTR) {}
    writer = 0;
}

unsigned char *file_read(const char *path, size_t *size, size_t max)
{
    struct stat st;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return NULL;
    unsigned char *d = NULL;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size > 0 && (size_t)st.st_size <= max)
        d = malloc(st.st_size + 1);
    size_t got = 0;
    while (d && got < (size_t)st.st_size) {
        ssize_t r = read(fd, d + got, st.st_size - got);
        if (r <= 0) { free(d); d = NULL; break; }
        got += r;
    }
    close(fd);
    if (d) { d[got] = 0; *size = got; }
    return d;
}

static bool write_all(const char *path, const void *data, size_t n, bool sync)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    bool ok = fd >= 0;
    for (size_t done = 0; ok && done < n;) {
        ssize_t w = write(fd, (const char *)data + done, n - done);
        if (w <= 0) ok = false; else done += w;
    }
    if (ok && sync) ok = !fsync(fd) && !syncfs(fd);
    if (fd >= 0) close(fd);
    if (!ok) perror(path);
    return ok;
}

/* FAT keeps names and contents apart and writes them in any order, so renaming over a file
 * can lose both the old and the new one if the power goes. Instead every step is on the card
 * before the next begins, and at every moment one of the three names is a complete copy. */
static bool replace(const char *path, const void *data, size_t n)
{
    char fresh[600], old[600], dir[600];
    snprintf(fresh, sizeof fresh, "%s.new", path);
    snprintf(old, sizeof old, "%s.old", path);
    snprintf(dir, sizeof dir, "%s", path);
    *strrchr(dir, '/') = 0;
    if (!write_all(fresh, data, n, true)) { unlink(fresh); return false; }
    int fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    bool had = access(path, F_OK) == 0;
    if (had) { rename(path, old); syncfs(fd); }
    bool ok = !rename(fresh, path);
    if (!ok) perror(path);
    syncfs(fd);
    if (had && ok) unlink(old);
    if (fd >= 0) close(fd);
    return ok;
}

static bool has_content(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && st.st_size > 0;
}

/* Finish what a power cut interrupted. */
static void repair(const char *dir)
{
    struct dirent *e;
    for (int pass = 0; pass < 2; pass++) {              /* a .new is at least as good as a .old */
        const char *ext = pass ? ".old" : ".new";
        DIR *d = opendir(dir);
        while (d && (e = readdir(d))) {
            char from[600], to[600];
            size_t n = strlen(e->d_name);
            if (n < 5 || strcmp(e->d_name + n - 4, ext)) continue;
            snprintf(from, sizeof from, "%s/%s", dir, e->d_name);
            snprintf(to, sizeof to, "%s/%.*s", dir, (int)n - 4, e->d_name);
            if (has_content(to) || !has_content(from)) { unlink(from); continue; }
            printf("put back %s\n", to);
            unlink(to);
            sync();
            rename(from, to);
            sync();
        }
        if (d) closedir(d);
    }
}

bool file_save_plain(const char *path, const void *data, size_t n)
{
    return write_all(path, data, n, false);
}

bool file_save(const char *path, const void *data, size_t n, bool background)
{
    file_wait();
    if (background && (writer = fork()) == 0) {
        alarm(30);
        _exit(replace(path, data, n) ? 0 : 1);
    }
    if (background && writer > 0) return true;
    writer = 0;
    return replace(path, data, n);
}

/* Where whoever is playing has their saves. The grown-ups' are inside the kids', so copying Saves keeps both. */
static const char *saves(void)
{
    static char p[2][240];
    snprintf(p[gloves_off], sizeof *p, "%s/Saves%s", root, gloves_off ? "/Gloves off" : "");
    return p[gloves_off];
}

/* ---- settings and state ---- */
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int parse_time(const char *s)
{
    int h, m;
    return sscanf(s, "%d:%d", &h, &m) == 2 ? clamp(h * 60 + m, 0, 1439) : 0;
}

static char *hidden, *favorites;            /* "\nid\nid\n" */

static char *id_find(char *ids, const char *id)        /* where the line break before it is */
{
    char k[300];
    snprintf(k, sizeof k, "\n%s\n", id);
    return ids ? strstr(ids, k) : NULL;
}

static void settings_load(void)
{
    char p[300];
    size_t n;
    settings = (Settings){ .limits = { 0, 0, 0 }, .max_volume = 70, .brightness = 60 };
    snprintf(p, sizeof p, "%s/settings.ini", root);
    char *d = (char *)file_read(p, &n, 1 << 20), *save, *dst;
    dst = hidden = calloc(1, d ? n + 3 : 3);
    *dst++ = '\n';
    for (char *l = d ? strtok_r(d, "\r\n", &save) : NULL; l; l = strtok_r(NULL, "\r\n", &save)) {
        char *v = strchr(l, '=');
        if (l[0] == '#' || !v) continue;
        *v++ = 0;
        if (!strcmp(l, "pin") && strlen(v) == 4 && strspn(v, "0123456789") == 4) strcpy(settings.pin, v);
        else if (!strcmp(l, "minutes_per_day")) settings.limits.daily_min = clamp(atoi(v), 0, 1440);
        else if (!strcmp(l, "bedtime")) settings.limits.bed_start = parse_time(v);
        else if (!strcmp(l, "wake_up")) settings.limits.bed_end = parse_time(v);
        else if (!strcmp(l, "loudest_volume")) settings.max_volume = clamp(atoi(v), 10, 100);
        else if (!strcmp(l, "brightness")) settings.brightness = clamp(atoi(v), 10, 100);
        else if (!strcmp(l, "hide")) dst += sprintf(dst, "%s\n", v);
    }
    free(d);
}

void settings_save(void)
{
    char p[300], *out;
    size_t n;
    FILE *f = open_memstream(&out, &n);
    const Limits *l = &settings.limits;
    fprintf(f, "# kidglOveS settings. Forgot the PIN? It is right here, or delete the line to pick a new one.\r\n");
    if (settings.pin[0]) fprintf(f, "pin=%s\r\n", settings.pin);
    fprintf(f, "# 0 = no limit\r\nminutes_per_day=%d\r\n", l->daily_min);
    fprintf(f, "# 24-hour clock. The same time twice = no bedtime\r\nbedtime=%02d:%02d\r\nwake_up=%02d:%02d\r\n",
            l->bed_start / 60, l->bed_start % 60, l->bed_end / 60, l->bed_end % 60);
    fprintf(f, "loudest_volume=%d\r\nbrightness=%d\r\n", settings.max_volume, settings.brightness);
    char *now;                             /* what "hidden" will be: the cards may be searched again */
    size_t len;
    FILE *h2 = open_memstream(&now, &len);
    fputc('\n', h2);
    for (int i = 0; i < ngames; i++) if (games[i].hidden) {
        fprintf(f, "hide=%s\r\n", games[i].id);
        fprintf(h2, "%s\n", games[i].id);
    }
    /* Those that aren't here now stay hidden: the second card may be back tomorrow. */
    for (const char *h = hidden ? hidden + 1 : ""; *h; h += strcspn(h, "\n") + 1) {
        int n = strcspn(h, "\n"), i = 0;
        while (i < ngames && (strncmp(games[i].id, h, n) || games[i].id[n])) i++;
        if (!n || i < ngames) continue;
        fprintf(f, "hide=%.*s\r\n", n, h);
        fprintf(h2, "%.*s\n", n, h);
    }
    fclose(h2);
    free(hidden);
    hidden = now;
    fclose(f);
    snprintf(p, sizeof p, "%s/settings.ini", root);
    file_save(p, out, n, false);
    free(out);
}

void state_load(void)
{
    char p[300];
    size_t n;
    State s = { .volume = 60 };
    snprintf(p, sizeof p, "%s/state.txt", saves());
    char *d = (char *)file_read(p, &n, 4096);
    if (d) sscanf(d, "day %d used %d bonus %d pass %lld volume %d seen %lld", &s.usage.day, &s.usage.used_sec,
                  &s.usage.bonus_sec, &s.usage.bed_pass_until, &s.volume, &s.last_seen);
    free(d);
    s.volume = clamp(s.volume, 0, 100);
    state = s;
}

void state_save(bool background)
{
    char p[300], b[256];
    Now n;
    plat_now(&n);
    state.last_seen = n.epoch;
    int len = snprintf(b, sizeof b, "day %d used %d bonus %d pass %lld volume %d seen %lld\n", state.usage.day,
                       state.usage.used_sec, state.usage.bonus_sec, state.usage.bed_pass_until, state.volume, state.last_seen);
    snprintf(p, sizeof p, "%s/state.txt", saves());
    file_save(p, b, len, background);
}

/* ---- zip: enough to pull one game out ---- */
static unsigned rd16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned rd32(const unsigned char *p) { return rd16(p) | (unsigned)rd16(p + 2) << 16; }

/* The first entry whose name is a known kind of game: its place in the directory. z is the last n bytes of the file,
 * and before is how many there are in front of them. */
static const unsigned char *zip_find(const unsigned char *z, size_t n, size_t before, const char *id, char *name, size_t name_max)
{
    if (n < 22) return NULL;
    size_t e = n - 22, stop = n > 65557 ? n - 65557 : 0;
    while (rd32(z + e) != 0x06054b50) if (e-- == stop) return NULL;
    size_t at = rd32(z + e + 16);
    if (at < before) return NULL;
    at -= before;
    for (unsigned i = rd16(z + e + 10); i; i--) {
        if (at + 46 > n || rd32(z + at) != 0x02014b50) return NULL;
        unsigned nl = rd16(z + at + 28);
        if (at + 46 + nl > n) return NULL;
        if (nl < name_max) {
            memcpy(name, z + at + 46, nl);
            name[nl] = 0;
            if (system_for(name, id)) return z + at;
        }
        at += 46 + nl + rd16(z + at + 30) + rd16(z + at + 32);
    }
    return NULL;
}

static unsigned char *zip_extract(const unsigned char *z, size_t n, const unsigned char *ent, size_t *size)
{
    size_t csize = rd32(ent + 20), usize = rd32(ent + 24), at = rd32(ent + 42);
    unsigned method = rd16(ent + 10);
    if (usize == 0 || usize > MAX_ROM || at + 30 > n) return NULL;
    at += 30 + rd16(z + at + 26) + rd16(z + at + 28);
    if (at > n || csize > n - at) return NULL;
    unsigned char *out = malloc(usize);
    bool ok = false;
    if (out && method == 0 && csize == usize) {
        memcpy(out, z + at, usize);
        ok = true;
    } else if (out && method == 8) {
        z_stream s = { .next_in = (unsigned char *)z + at, .avail_in = csize, .next_out = out, .avail_out = usize };
        ok = inflateInit2(&s, -15) == Z_OK;
        if (ok) { ok = inflate(&s, Z_FINISH) == Z_STREAM_END && s.total_out == usize; inflateEnd(&s); }
    }
    if (ok && crc32(0, out, usize) != rd32(ent + 16)) ok = false;
    if (!ok) { free(out); return NULL; }
    *size = usize;
    return out;
}

/* Only the end of the file is read: there can be hundreds of them. */
static const System *zip_system(const char *path, long long size, const char *id)
{
    char name[256];
    const System *s = NULL;
    size_t n = size < (long long)ZIP_END ? (size_t)size : ZIP_END;
    int fd = size > 0 && size <= (long long)MAX_ROM ? open(path, O_RDONLY | O_CLOEXEC) : -1;
    if (fd < 0) return NULL;
    unsigned char *z = malloc(n);
    if (z && pread(fd, z, n, size - n) == (ssize_t)n && zip_find(z, n, size - n, id, name, sizeof name)) s = system_for(name, id);
    free(z);
    close(fd);
    return s;
}

bool game_built_in(const Game *g) { return g->sys == &builtin; }

void game_path(const Game *g, char path[512]) { snprintf(path, 512, "%s/%s", place(g->place), g->id); }

unsigned char *game_load(const Game *g, size_t *size, char ext[8], char path[512])
{
    game_path(g, path);
    unsigned char *d = file_read(path, size, MAX_ROM);
    const char *dot = strrchr(path, '.');
    snprintf(ext, 8, "%s", dot ? dot + 1 : "");
    if (!d || !dot || strcasecmp(dot, ".zip")) return d;
    char name[256];
    const unsigned char *ent = zip_find(d, *size, 0, g->id, name, sizeof name);
    unsigned char *rom = ent ? zip_extract(d, *size, ent, size) : NULL;
    if (ent) snprintf(ext, 8, "%s", strrchr(name, '.') + 1);
    free(d);
    path[0] = 0;
    return rom;
}

/* ---- library ---- */
static void pretty_name(const char *file, char *out, size_t max)
{
    char b[256];
    snprintf(b, sizeof b, "%s", file);
    char *dot = strrchr(b, '.');
    if (dot) *dot = 0;
    char *tag = strpbrk(b, "([");           /* "(USA) [!]" */
    if (tag && tag > b) *tag = 0;
    for (char *p = b; *p; p++) if (*p == '_') *p = ' ';
    size_t n = strlen(b);
    while (n && b[n - 1] == ' ') b[--n] = 0;
    char *the = strstr(b, ", The");         /* "Legend of X, The - Y" */
    if (the && (!the[5] || the[5] == ' ')) {
        *the = 0;
        snprintf(out, max, "The %.120s%.100s", b, the + 5);
    } else snprintf(out, max, "%.127s", b);
}

static void add_game(const char *id, const char *name, const System *s, int where)
{
    if (ngames % 64 == 0) {
        Game *g = realloc(games, (ngames + 64) * sizeof *g);
        if (!g) return;
        games = g;
    }
    Game *g = &games[ngames++];
    snprintf(g->id, sizeof g->id, "%s", id);
    snprintf(g->name, sizeof g->name, "%s", name);
    g->sys = s;
    g->place = where;
    g->hidden = id_find(hidden, id);
    g->looked = false;
}

/* Every picture on the cards, for those whose name isn't exactly that of the game. */
static struct { char id[256]; int place; } *pics;
static int npics;

static bool is_picture(const char *file)
{
    const char *dot = strrchr(file, '.');
    return dot && (!strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg"));
}

static void add_picture(const char *id, int where)
{
    if (npics % 64 == 0) {
        void *p = realloc(pics, (npics + 64) * sizeof *pics);
        if (!p) return;
        pics = p;
    }
    snprintf(pics[npics].id, sizeof pics[npics].id, "%s", id);
    pics[npics++].place = where;
}

/* The same letters and digits: "Super Mario Bros." and "super_mario_bros" */
static bool same_name(const char *a, const char *b)
{
    for (bool any = false;; a++, b++, any = true) {
        while (*a && !(*a & 0x80) && !isalnum((unsigned char)*a)) a++;
        while (*b && !(*b & 0x80) && !isalnum((unsigned char)*b)) b++;
        if (!*a || !*b) return any && *a == *b;
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    }
}

/* Files that belong to a disc and are no games themselves: what a .cue or .m3u mentions. */
static char (*parts)[256];
static int nparts;

static void add_part(const char *name, void *list)
{
    const char *id = list, *slash = strrchr(id, '/');
    if (nparts % 64 == 0) {
        void *p = realloc(parts, (nparts + 64) * sizeof *parts);
        if (!p) return;
        parts = p;
    }
    snprintf(parts[nparts++], sizeof *parts, "%.*s%s", slash ? (int)(slash - id) + 1 : 0, id, name);
}

static int by_part(const void *a, const void *b) { return strcasecmp(a, b); }

/* From the games of one place, which start at "first" */
static void drop_parts(int first)
{
    int kept = first;
    if (!nparts) return;
    qsort(parts, nparts, sizeof *parts, by_part);
    for (int i = first; i < ngames; i++)
        if (!bsearch(games[i].id, parts, nparts, sizeof *parts, by_part)) games[kept++] = games[i];
    ngames = kept;
}

/* Folders without games: our own, and what a computer keeps deleted files in */
static bool no_games(const char *folder, bool top)
{
    static const char *ours[] = { "Games", "Saves", "BIOS", "Logs" };       /* Games is a place of its own */
    for (int i = 0; top && i < 4; i++) if (!strcasecmp(folder, ours[i])) return true;
    return !strcasecmp(folder, "$RECYCLE.BIN");
}

/* README.md is no Mega Drive game. Those start with addresses, and those have zeros in them. */
static bool is_text(const char *path)
{
    const char *dot = strrchr(path, '.');
    char b[256];
    if (!dot || strcasecmp(dot, ".md")) return false;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    ssize_t n = fd < 0 ? 0 : read(fd, b, sizeof b);
    if (fd >= 0) close(fd);
    return n > 0 && !memchr(b, 0, n);
}

static void scan(int where, const char *sub, int depth)
{
    char dir[512];
    struct dirent *e;
    snprintf(dir, sizeof dir, "%s%s%s", place(where), *sub ? "/" : "", sub);
    DIR *d = opendir(dir);
    while (d && (e = readdir(d))) {
        char id[256], path[800], name[128];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        if (snprintf(id, sizeof id, "%s%s%s", sub, *sub ? "/" : "", e->d_name) >= (int)sizeof id) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (stat(path, &st)) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 32 && !no_games(e->d_name, where % 2 && !depth)) scan(where, id, depth + 1);
            continue;
        }
        if (is_picture(e->d_name)) { add_picture(id, where); continue; }
        const char *dot = strrchr(e->d_name, '.');
        bool disc = disc_file(e->d_name);
        if (disc) disc_parts(path, add_part, id);
        const System *s = disc ? system_for_disc(path, id)
                        : dot && !strcasecmp(dot, ".zip") ? zip_system(path, st.st_size, id) : system_for(e->d_name, id);
        if (!s || is_text(path)) continue;
        pretty_name(e->d_name, name, sizeof name);
        add_game(id, name, s, where);
    }
    if (d) closedir(d);
}

/* The same id in two places is one game, with one set of saves. The first place counts. */
static int by_id(const void *a, const void *b)
{
    const Game *x = a, *y = b;
    int c = strcasecmp(x->id, y->id);
    return c ? c : x->place - y->place;
}

static void drop_doubles(void)
{
    int kept = 0;
    qsort(games, ngames, sizeof *games, by_id);
    for (int i = 0; i < ngames; i++)
        if (!kept || games[i].place == games[kept - 1].place || strcasecmp(games[i].id, games[kept - 1].id)) games[kept++] = games[i];
    ngames = kept;
}

static int by_name(const void *a, const void *b)
{
    const Game *x = a, *y = b;
    int c = strcasecmp(x->name, y->name);
    return c ? c : strcmp(x->id, y->id);
}

static void to_front(const char *id, int place)
{
    for (int i = place; i < ngames; i++) {
        if (strcmp(games[i].id, id)) continue;
        Game g = games[i];
        memmove(games + place + 1, games + place, (i - place) * sizeof g);
        games[place] = g;
        return;
    }
}

#define RECENT 6
static int recent_read(char ids[RECENT][256])
{
    char p[300], *save;
    size_t n;
    int k = 0;
    snprintf(p, sizeof p, "%s/recent.txt", saves());
    char *d = (char *)file_read(p, &n, 8192);
    for (char *l = d ? strtok_r(d, "\n", &save) : NULL; l && k < RECENT; l = strtok_r(NULL, "\n", &save))
        snprintf(ids[k++], 256, "%s", l);
    free(d);
    return k;
}

static void library_sort(void)
{
    char ids[RECENT][256];
    qsort(games, ngames, sizeof *games, by_name);
    if (!gloves_off) for (int i = recent_read(ids) - 1; i >= 0; i--) to_front(ids[i], 0);
}

/* ---- favorites: one id on each line, also of games that aren't here now: the second card may be back tomorrow ---- */
static void favorites_load(void)
{
    char p[300], *save;
    size_t n;
    snprintf(p, sizeof p, "%s/favorites.txt", saves());
    char *d = (char *)file_read(p, &n, 1 << 20);
    free(favorites);
    char *dst = favorites = calloc(1, d ? n + 3 : 3);
    *dst++ = '\n';
    for (char *l = d ? strtok_r(d, "\r\n", &save) : NULL; l; l = strtok_r(NULL, "\r\n", &save)) dst += sprintf(dst, "%s\n", l);
    free(d);
}

bool favorite(const Game *g) { return id_find(favorites, g->id); }

void favorite_switch(const Game *g)
{
    char p[300], *was = id_find(favorites, g->id);
    size_t n = strlen(favorites), len = strlen(g->id) + 1;
    if (was) memmove(was, was + len, n - (was - favorites) - len + 1);
    else {
        char *more = realloc(favorites, n + len + 1);
        if (!more) return;
        favorites = more;
        sprintf(favorites + n, "%s\n", g->id);
    }
    snprintf(p, sizeof p, "%s/favorites.txt", saves());
    file_save(p, favorites + 1, strlen(favorites + 1), true);
}

int favorites_list(int *list)
{
    int n = 0;
    for (int i = 0; i < ngames; i++) if (favorite(&games[i])) list[n++] = i;
    return n;
}

void gloves_take(bool off)
{
    state_save(false);
    gloves_off = off;
    mkdir(saves(), 0755);
    repair(saves());
    state_load();
    if (off) favorites_load();
    library_sort();
}

void library_scan(void)
{
    ngames = npics = 0;
    add_game("builtin/2048", "2048", &builtin, 0);
    for (int i = 0; i < (*second ? PLACES : 2); i++) {
        int first = ngames;
        nparts = 0;
        scan(i, "", 0);
        drop_parts(first);
    }
    drop_doubles();
    library_sort();
}

void library_played(const Game *g)
{
    char ids[RECENT][256], out[RECENT * 260], p[300], id[256];
    if (gloves_off) return;
    int k = recent_read(ids);
    snprintf(id, sizeof id, "%s", g->id);
    int n = snprintf(out, sizeof out, "%s\n", id), kept = 1;
    for (int i = 0; i < k && kept < RECENT; i++)
        if (strcmp(ids[i], id)) { n += snprintf(out + n, sizeof out - n, "%s\n", ids[i]); kept++; }
    snprintf(p, sizeof p, "%s/recent.txt", saves());
    file_save_plain(p, out, n);
    to_front(id, 0);
}

void save_path(const Game *g, const char *ext, char out[512])
{
    char flat[256];
    snprintf(flat, sizeof flat, "%s", g->id);
    for (char *p = flat; *p; p++) if (*p == '/') *p = '~';
    /* The card takes names of up to 255 letters, and there is ".state.new" to come. */
    if (strlen(flat) > 240) {
        unsigned h = 2166136261u;
        for (const char *p = flat; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
        int n = 230;
        while (n && (flat[n] & 0xc0) == 0x80) n--;          /* not in the middle of a letter */
        snprintf(flat + n, sizeof flat - n, "~%08x", h);
    }
    snprintf(out, 512, "%s/%s.%s", saves(), flat, ext);
}

bool progress_kept(const Game *g)
{
    char p[512];
    save_path(g, "state", p);
    return has_content(p);
}

void progress_forget(Game *g)
{
    /* The half-written ones first, or repair() could bring the moment back. The disc and the picture belong to it. */
    static const char *ext[] = { "state.new", "state.old", "state", "loading", "disc", "pic",
                                 "srm.new", "srm.old", "srm" };
    char p[512];
    file_wait();
    int n = game_built_in(g) ? 9 : 6;      /* 2048 keeps its board in the .srm */
    for (int i = 0; i < n; i++) { save_path(g, ext[i], p); unlink(p); }
    sync();
    g->looked = false;                     /* so the shelf takes a new picture */
    printf("%s: starts over next time\n", g->id);
}

void saves_folder(const Game *g, char out[512])
{
    save_path(g, "files", out);
    mkdir(out, 0755);
}

const char *bios_folder(void)
{
    static char p[300];
    snprintf(p, sizeof p, "%s/BIOS", root);
    return p;
}

bool bios_has(const char *file)
{
    char p[600];
    snprintf(p, sizeof p, "%s/%s", bios_folder(), file);
    return has_content(p);
}

bool bios_ready(const System *s, char missing[64])
{
    for (const char *p = s->needs; p && *p; p += strspn(p, " ")) {
        const char *end = p + strcspn(p, " ");
        bool found = false;
        snprintf(missing, 64, "%.*s", (int)strcspn(p, " |"), p);
        while (p < end) {
            char file[64];
            size_t n = strcspn(p, " |");
            snprintf(file, sizeof file, "%.*s", (int)n, p);
            found |= bios_has(file);
            p += n + (p[n] == '|');
        }
        if (!found) return false;
    }
    return true;
}

/* ---- pictures ---- */
#define SNAP_W (W / 2)
#define SNAP_H (H / 2)

void game_snapshot(const Game *g)
{
    static uint16_t s[SNAP_W * SNAP_H];
    char p[512];
    for (int y = 0; y < SNAP_H; y++)
        for (int x = 0; x < SNAP_W; x++) {
            Px c = fb[y * 2 * W + x * 2];
            s[y * SNAP_W + x] = (c >> 8 & 0xf800) | (c >> 5 & 0x07e0) | (c >> 3 & 0x1f);
        }
    save_path(g, "pic", p);
    file_save_plain(p, s, sizeof s);
}

static Image shrink(Image im, int w, int h)
{
    /* Draw it into a corner of the screen buffer and lift it back out. */
    static Px keep[W * H];
    if (!im.px) return im;
    memcpy(keep, fb, sizeof fb);
    ui_image(&im, 0, 0, w, h, 0);
    ui_free_image(&im);
    im = (Image){ w, h, malloc(w * h * sizeof(Px)) };
    for (int y = 0; im.px && y < h; y++) memcpy(im.px + y * w, fb + y * W, w * sizeof(Px));
    memcpy(fb, keep, sizeof fb);
    return im;
}

/* A cover in one piece. What it leaves free is filled with a dark blur of itself. */
static Image fit(Image im, int w, int h)
{
    enum { BW = 8, BH = 6 };
    static Px keep[W * H];
    Px blur[BH][BW];
    int fw = w, fh = im.px ? im.h * w / im.w : 0;
    if (fh > h) { fh = h; fw = im.w * h / im.h; }
    /* Nearly the right shape: fill the tile. A sliver would be no use either. */
    if (!im.px || (fw * 8 >= w * 7 && fh * 8 >= h * 7) || fw < w / 6 || fh < h / 6) return shrink(im, w, h);
    memcpy(keep, fb, sizeof fb);
    ui_image(&im, 0, 0, BW, BH, 0);
    for (int y = 0; y < BH; y++) memcpy(blur[y], fb + y * W, sizeof blur[y]);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int u = x * (BW - 1) * 256 / w, v = y * (BH - 1) * 256 / h, a = u & 255, b = v & 255;
            const Px *t = &blur[v >> 8][u >> 8], *l = t + BW;
            Px out = 0;
            for (int c = 0; c < 24; c += 8) {
                int top = (t[0] >> c & 255) * (256 - a) + (t[1] >> c & 255) * a;
                int low = (l[0] >> c & 255) * (256 - a) + (l[1] >> c & 255) * a;
                out |= (Px)(((top >> 8) * (256 - b) + (low >> 8) * b) * 9 >> 12) << c;     /* 9/16 as bright */
            }
            fb[y * W + x] = out;
        }
    ui_image(&im, (w - fw) / 2, (h - fh) / 2, fw, fh, 0);
    ui_free_image(&im);
    im = (Image){ w, h, malloc(w * h * sizeof(Px)) };
    for (int y = 0; im.px && y < h; y++) memcpy(im.px + y * w, fb + y * W, w * sizeof(Px));
    memcpy(fb, keep, sizeof fb);
    return im;
}

/* Unpacking a big cover takes the handheld a good part of a second, so the finished tile is kept
 * next to the saves. It counts only for the very same file, size and date. */
typedef struct { char what[8]; int w, h; long long size, changed; unsigned file; int spare; } TileHead;

static Image cover(const Game *g, const char *file, int w, int h)
{
    TileHead want = { .what = "kgtile1", .w = w, .h = h };
    char p[512];
    struct stat st;
    size_t n, all = sizeof want + (size_t)w * h * 3;
    if (stat(file, &st)) return (Image){0};
    want.size = st.st_size;
    want.changed = st.st_mtime;
    want.file = 2166136261u;
    for (const char *c = file; *c; c++) want.file = (want.file ^ (unsigned char)*c) * 16777619u;

    save_path(g, "tile", p);
    unsigned char *d = file_read(p, &n, all);
    if (d && n == all && !memcmp(d, &want, sizeof want)) {
        Image im = { w, h, malloc((size_t)w * h * sizeof(Px)) };
        unsigned char *c = d + sizeof want;
        for (int i = 0; im.px && i < w * h; i++, c += 3) im.px[i] = (Px)c[0] << 16 | c[1] << 8 | c[2];
        free(d);
        return im.px ? im : (Image){0};
    }
    free(d);

    Image im = ui_load_image(file);
    if (im.px) im = fit(im, w, h);
    if (im.px && (d = malloc(all))) {
        unsigned char *c = d + sizeof want;
        memcpy(d, &want, sizeof want);
        for (int i = 0; i < w * h; i++, c += 3) { c[0] = im.px[i] >> 16; c[1] = im.px[i] >> 8; c[2] = im.px[i]; }
        file_save_plain(p, d, all);
        free(d);
    }
    return im;
}

Image game_picture(const Game *g, int w, int h)
{
    static const char *ext[] = { "png", "jpg", "jpeg", "PNG", "JPG" };
    char p[600];
    size_t n;
    for (int i = 0; i < 5; i++) {
        snprintf(p, sizeof p, "%s/%s", place(g->place), g->id);
        char *dot = strrchr(p, '.');
        if (!dot || dot < strrchr(p, '/')) break;
        snprintf(dot + 1, p + sizeof p - dot - 1, "%s", ext[i]);
        if (access(p, R_OK)) continue;
        Image im = cover(g, p, w, h);
        if (im.px) return im;
    }
    for (int i = 0; i < npics; i++) {
        const char *file = strrchr(pics[i].id, '/');
        char name[128];
        pretty_name(file ? file + 1 : pics[i].id, name, sizeof name);
        if (!same_name(name, g->name)) continue;
        snprintf(p, sizeof p, "%s/%s", place(pics[i].place), pics[i].id);
        Image im = cover(g, p, w, h);
        if (im.px) return im;
    }
    save_path(g, "pic", p);
    uint16_t *s = (uint16_t *)file_read(p, &n, 1 << 20);
    if (!s && gloves_off) {                /* never played by a grown-up: the kids' picture is better than none */
        gloves_off = false;
        save_path(g, "pic", p);
        gloves_off = true;
        s = (uint16_t *)file_read(p, &n, 1 << 20);
    }
    Image im = {0};
    if (s && n == SNAP_W * SNAP_H * 2 && (im.px = malloc(SNAP_W * SNAP_H * sizeof(Px)))) {
        im.w = SNAP_W;
        im.h = SNAP_H;
        for (int i = 0; i < SNAP_W * SNAP_H; i++)
            im.px[i] = (s[i] & 0xf800) << 8 | (s[i] & 0x07e0) << 5 | (s[i] & 0x1f) << 3;
    }
    free(s);
    return shrink(im, w, h);
}

void store_init(const char *r, const char *r2)
{
    char p[300];
    snprintf(root, sizeof root, "%s", r);
    snprintf(second, sizeof second, "%s", r2 ? r2 : "");
    snprintf(p, sizeof p, "%s/Games", root); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/Saves", root); mkdir(p, 0755);
    mkdir(bios_folder(), 0755);
    repair(root);
    snprintf(p, sizeof p, "%s/Saves", root); repair(p);
    settings_load();
    gloves_off = true;                     /* a grown-up may have been the last to see the time */
    state_load();
    long long seen = state.last_seen;
    gloves_off = false;
    state_load();
    if (seen > state.last_seen) state.last_seen = seen;
    library_scan();
    if (getenv("KG_LIST")) for (int i = 0; i < ngames; i++) printf("game\t%s\t%s\n", games[i].id, games[i].sys->label);      /* for tests */
}
