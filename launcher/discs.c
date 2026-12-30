#define _GNU_SOURCE
#include "discs.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

static const char *ending(const char *path)
{
    const char *dot = strrchr(path, '.');
    return dot && !strchr(dot, '/') ? dot + 1 : "";
}

bool disc_file(const char *path)
{
    const char *e = ending(path);
    return !strcasecmp(e, "cue") || !strcasecmp(e, "chd") || !strcasecmp(e, "iso") || !strcasecmp(e, "m3u");
}

/* A name from inside a list file, seen from the folder that file is in */
static void beside(const char *list, const char *name, char *out, size_t max)
{
    const char *slash = strrchr(list, '/');
    if (*name == '/' || !slash) snprintf(out, max, "%s", name);
    else snprintf(out, max, "%.*s/%s", (int)(slash - list), list, name);
}

/* FILE "Some Game (Track 1).bin" BINARY */
static bool cue_file(const char *line, char name[256])
{
    line += strspn(line, " \t\xef\xbb\xbf");
    if (strncasecmp(line, "FILE", 4) || (line[4] != ' ' && line[4] != '\t')) return false;
    line += 4 + strspn(line + 4, " \t");
    const char *end = *line == '"' ? strchr(++line, '"') : strpbrk(line, " \t\r\n");
    if (!end || end == line) return false;
    snprintf(name, 256, "%.*s", (int)(end - line), line);
    return true;
}

static bool m3u_file(const char *line, char name[256])
{
    line += strspn(line, " \t\xef\xbb\xbf");
    size_t n = strcspn(line, "|\r\n");
    while (n && (line[n - 1] == ' ' || line[n - 1] == '\t')) n--;
    if (!n || *line == '#') return false;
    snprintf(name, 256, "%.*s", (int)n, line);
    return true;
}

void disc_parts(const char *path, void (*part)(const char *, void *), void *arg)
{
    char line[600], name[256];
    bool cue = !strcasecmp(ending(path), "cue"), m3u = !strcasecmp(ending(path), "m3u");
    FILE *f = cue || m3u ? fopen(path, "r") : NULL;
    for (int i = 0; f && i < 1000 && fgets(line, sizeof line, f); i++)
        if (cue ? cue_file(line, name) : m3u_file(line, name)) part(name, arg);
    if (f) fclose(f);
}

/* ---- looking inside ---- */
typedef struct { FILE *f; long long start; int size, skip; } Track;    /* skip: what comes before the data in a sector */

static bool sector(const Track *t, unsigned n, unsigned char d[2048])
{
    return !fseeko(t->f, t->start + (long long)n * t->size + t->skip, SEEK_SET) && fread(d, 1, 2048, t->f) == 2048;
}

static bool track_open(Track *t, const char *file, long long start)
{
    static const unsigned char sync[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
    unsigned char h[16];
    *t = (Track){ fopen(file, "rb"), start, 2048, 0 };
    if (!t->f) return false;
    if (!fseeko(t->f, start, SEEK_SET) && fread(h, 1, 16, t->f) == 16 && !memcmp(h, sync, 12)) {
        t->size = 2352;
        t->skip = h[15] == 2 ? 24 : 16;
    }
    return true;
}

/* The first track with data on it. PC Engine discs begin with a spoken warning instead. */
static bool cue_track(Track *t, const char *cue)
{
    char line[600], name[256] = "", file[800], mode[32];
    int n, m, s, fr;
    bool data = false, found = false;
    FILE *f = fopen(cue, "r");
    for (int i = 0; f && !found && i < 1000 && fgets(line, sizeof line, f); i++) {
        if (cue_file(line, name)) continue;
        if (sscanf(line, " TRACK %d %31s", &n, mode) == 2) data = !strncasecmp(mode, "MODE", 4);
        else if (data && *name && sscanf(line, " INDEX 01 %d:%d:%d", &m, &s, &fr) == 3) {
            beside(cue, name, file, sizeof file);      /* what comes before it is sound: 2352 bytes a sector */
            found = track_open(t, file, ((m * 60LL + s) * 75 + fr) * 2352);
            break;
        }
    }
    if (f) fclose(f);
    return found;
}

static Disc look(const Track *t)
{
    unsigned char d[2048];
    if (!sector(t, 0, d)) return DISC_CANT_TELL;
    if (!memcmp(d, "SEGADISCSYSTEM", 14) || !memcmp(d, "SEGABOOTDISC", 12) || !memcmp(d, "SEGADISC", 8)) return DISC_MCD;
    if (sector(t, 1, d) && !memcmp(d + 32, "PC Engine CD-ROM SYSTEM", 23)) return DISC_PCE;
    if (!sector(t, 16, d) || memcmp(d + 1, "CD001", 5)) return DISC_OTHER;
    if (!memcmp(d + 8, "PLAYSTATION", 11)) return DISC_PS1;
    /* A Neo Geo CD says nothing about itself, but always has this list of what to load. */
    unsigned root = d[158] | d[159] << 8 | d[160] << 16 | (unsigned)d[161] << 24;
    for (unsigned i = 0; i < 4 && sector(t, root + i, d); i++)
        if (memmem(d, sizeof d, "IPL.TXT", 7)) return DISC_NEO;
    return DISC_OTHER;
}

static void first_part(const char *name, void *arg)
{
    if (!*(char *)arg) snprintf(arg, 256, "%s", name);
}

Disc disc_kind(const char *path)
{
    const char *e = ending(path);
    char first[256] = "", file[800];
    Track t;
    if (!strcasecmp(e, "m3u")) {
        disc_parts(path, first_part, first);
        if (!*first || !strcasecmp(ending(first), "m3u")) return DISC_CANT_TELL;
        beside(path, first, file, sizeof file);
        return disc_kind(file);
    }
    if (!strcasecmp(e, "cue") ? !cue_track(&t, path) : strcasecmp(e, "iso") || !track_open(&t, path, 0)) return DISC_CANT_TELL;
    Disc d = look(&t);
    fclose(t.f);
    return d;
}
