/* OutRun 2 SP SDX in stereo. Included by stereo.c.
 *
 * The game multiplies its matrices on the CPU and hands each object's whole
 * transform to its vertex programs, so changing GL_PROJECTION moves nothing.
 * What every program shares is its last step: a clip-space position written
 * to o[HPOS]. Each program is given a tail as it is loaded that multiplies
 * that position by c[248..251], which holds the current eye's matrix for the
 * world and the identity for the HUD, menus, shadow and reflection passes. */
#include <ctype.h>
#include <stddef.h>
#define EYE_REG 248
#define EYE_TAIL_ROOM 512

static const char *eye_token(const char *p, const char *end, const char *name)
{
    size_t n = strlen(name);
    for (; p + n <= end; p++)
        if (!memcmp(p, name, n) && !isalnum((unsigned char)p[n])) return p;
    return NULL;
}

/* The program with the eye step added, or NULL if it cannot take one.
 * The caller frees it. */
static char *eye_program(const char *src, size_t len, const char **why)
{
    const char *end = src + len, *p, *last = NULL;
    *why = "not VP2.0";
    if (len < 16 || !eye_token(src, end, "!!VP2.0")) return NULL;
    *why = "no o[HPOS]";
    size_t uses = 0;
    for (p = src; p + 7 <= end; p++) if (!memcmp(p, "o[HPOS]", 7)) uses++;
    if (!uses) return NULL;
    *why = "uses the eye registers";
    for (int i = 0; i < 4; i++) {
        char r[16]; snprintf(r, sizeof r, "c[%d]", EYE_REG + i);
        for (p = src; p + strlen(r) <= end; p++) if (!memcmp(p, r, strlen(r))) return NULL;
    }
    /* A temporary the program does not name. */
    int temp = -1;
    for (int i = 15; i >= 0 && temp < 0; i--) {
        char r[8]; snprintf(r, sizeof r, "R%d", i);
        int used = 0;
        for (p = src; (p = eye_token(p, end, r)) != NULL; p++)
            if (p == src || (!isalnum((unsigned char)p[-1]) && p[-1] != '_')) { used = 1; break; }
        if (!used) temp = i;
    }
    *why = "no END";
    for (p = src; (p = eye_token(p, end, "END")) != NULL; p++)
        if (p == src || !isalnum((unsigned char)p[-1])) last = p;
    if (!last) return NULL;
    char from[8];
    const char *key = "MOV o[HPOS], R13;", *move = NULL;
    if (temp < 0) {     /* every temporary taken: the usual last step can be replaced where it stands */
        *why = "no spare temporary";
        for (p = src; p + strlen(key) <= end; p++) if (!memcmp(p, key, strlen(key))) { move = p; break; }
        if (!move || uses != 1) return NULL;
        snprintf(from, sizeof from, "R13");
    } else snprintf(from, sizeof from, "R%d", temp);
    char tail[EYE_TAIL_ROOM];
    snprintf(tail, sizeof tail,
             "DP4 o[HPOS].x, %s, c[%d];\nDP4 o[HPOS].y, %s, c[%d];\n"
             "DP4 o[HPOS].z, %s, c[%d];\nDP4 o[HPOS].w, %s, c[%d];\n",
             from, EYE_REG, from, EYE_REG + 1, from, EYE_REG + 2, from, EYE_REG + 3);
    char *out = (char *)malloc(len + sizeof tail + 1), *d = out;
    *why = "out of memory";
    if (!out) return NULL;
    for (p = src; p < end;) {
        if (move) {
            if (p == move) { d += sprintf(d, "%s", tail); p += strlen(key); continue; }
        } else {
            if (p == last) { d += sprintf(d, "%s", tail); last = NULL; }
            if (p + 7 <= end && !memcmp(p, "o[HPOS]", 7)) { d += sprintf(d, "%s", from); p += 7; continue; }
        }
        *d++ = *p++;
    }
    *d = 0;
    *why = NULL;
    return out;
}

/* Rows for one eye, taking the game's clip space to that eye's. shift is
 * where the scene moves in game units (+ for the left eye); things at
 * distance `screen` keep their place, so they sit at the display's depth.
 * With w' = the camera-space 1 recovered from clip z and w,
 *     x += P[0] * shift * (w' - w / screen). */
static void eye_rows(const float *P, float shift, float screen, float rows[16])
{
    memset(rows, 0, 64);
    rows[0] = rows[5] = rows[10] = rows[15] = 1;
    if (P[14] == 0) return;
    rows[2] = P[0] * shift / P[14];
    rows[3] = P[0] * shift * (P[10] / P[14] - 1 / screen);
}
