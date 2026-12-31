/* Views fixed to the car, for the headset: the driver's seat, the dashboard
 * and the front bumper. Included by stereo.c.
 *
 * The rear view hangs on the game's chase camera, which rises, lags and
 * swings. The seat hangs on the car: its place and angles are where the ghost
 * car's (or2_ghost.h) are read from, x to the right, y up, z to the rear, the
 * ground at 0. The chase camera goes on deciding what the game draws.
 *
 * The game's view button (or End) goes to the next one: behind the car, inside,
 * dashboard, front. The game itself stays behind the car, the only view in
 * which it draws all of it; a click of the right stick is its own view button,
 * should it ever be elsewhere. The numpad moves the view (4 6, 8 2, 9 3), and Pit stop does so with the race
 * held still (or2_seat_menu.h); each car keeps its own places, in
 * Local\vr-seat.txt. */
#define SEAT_CARS 16
enum { SEAT_REAR, SEAT_INSIDE, SEAT_DASH, SEAT_FRONT, SEAT_VIEWS };
static int   g_seat_on, g_seat_live;        /* the view asked for; and the one in this picture, 0 behind the car */
static float g_seats[SEAT_VIEWS][SEAT_CARS][3], g_seat_near = 0.2f;
static float g_seat_pose[16];               /* the car in camera space, for a marked picture's log */
static const float seat_usual[SEAT_VIEWS][3] = { { 0 }, { -0.36f, 1.05f, 0.20f }, { 0, 1.02f, -0.55f }, { 0, 0.60f, -2.25f } };
static const char *const seat_name[] = { "behind the car", "inside", "dashboard", "front of the car" };
static const char seat_file[] = "../../../vr-seat.txt";

static void seat_load(void)
{
    for (int k = 0; k < SEAT_VIEWS; k++) for (int i = 0; i < SEAT_CARS; i++) memcpy(g_seats[k][i], seat_usual[k], sizeof seat_usual[k]);
    FILE *f = fopen(seat_file, "r");
    if (!f) return;
    char line[128]; int car, k; float v[3];
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "car %d %f %f %f", &car, &v[0], &v[1], &v[2]) == 4 && car >= 0 && car < SEAT_CARS &&
            fabsf(v[0]) < 2 && fabsf(v[1]) < 3 && fabsf(v[2]) < 4) memcpy(g_seats[SEAT_INSIDE][car], v, sizeof v);
        else if (sscanf(line, "place %d %d %f %f %f", &k, &car, &v[0], &v[1], &v[2]) == 5 && k >= 0 && k < SEAT_VIEWS && car >= 0 && car < SEAT_CARS &&
            fabsf(v[0]) < 3 && fabsf(v[1]) < 3 && fabsf(v[2]) < 7) memcpy(g_seats[k][car], v, sizeof v);
        else if (sscanf(line, "cockpit %d", &car) == 1) g_seat_on = car != 0;      /* as the first version wrote it */
        else if (sscanf(line, "view %d", &k) == 1 && k >= 0 && k < SEAT_VIEWS) g_seat_on = k;
        else if (sscanf(line, "near %f", &v[0]) == 1 && v[0] >= 0.05f && v[0] <= 0.5f) g_seat_near = v[0];
    }
    fclose(f);
}

static void seat_save(void)
{
    FILE *f = fopen(seat_file, "w");
    if (!f) return;
    fprintf(f, "view %d\nnear %.2f\n", g_seat_on, g_seat_near);
    for (int k = 0; k < SEAT_VIEWS; k++) for (int i = 0; i < SEAT_CARS; i++) {
        const float *s = g_seats[k][i];
        if (memcmp(s, seat_usual[k], sizeof seat_usual[k])) fprintf(f, "place %d %d %.3f %.3f %.3f\n", k, i, s[0], s[1], s[2]);
    }
    fclose(f);
}

static float *seat_now(void)
{
    uint32_t car = rd32(GVA(0x8304048));
    return g_seats[g_seat_on][car < SEAT_CARS ? car : 0];
}

/* The car's axes and place in the world: T Ry Rx Rz. */
static void seat_car(const float pos[3], const int16_t turn[3], float *m)
{
    const float k = 6.283185307f / 65536;
    const float sx = sinf(turn[0] * k), cx = cosf(turn[0] * k), sy = sinf(turn[1] * k), cy = cosf(turn[1] * k), sz = sinf(turn[2] * k), cz = cosf(turn[2] * k);
    m[0] = cy * cz + sy * sx * sz;  m[1] = cx * sz;  m[2] = -sy * cz + cy * sx * sz;  m[3] = 0;
    m[4] = -cy * sz + sy * sx * cz; m[5] = cx * cz;  m[6] = sy * sz + cy * sx * cz;   m[7] = 0;
    m[8] = sy * cx;                 m[9] = -sx;      m[10] = cy * cx;                 m[11] = 0;
    m[12] = pos[0]; m[13] = pos[1]; m[14] = pos[2]; m[15] = 1;
}

static int g_seat_again;                /* a picture drawn once more: the car stays where it was drawn, not where it has got to */
/* Where the car's body is. Its place in memory runs along the road; the body
 * itself bobs up to a centimetre and leans a degree or more on top of that,
 * other than the picture before. A seat that takes the lean from the last
 * picture shakes against the cabin, and one that takes it whole shakes the
 * world. So the two are told apart:
 *   the cabin    each piece of the car goes by the body as it is in this very
 *                picture, and stands still around the player;
 *   the world    goes by the place in memory and a lean that follows slowly.
 * The body in this picture is the matrix the game has made for it, once it
 * has been found in memory (seat_search), else the first piece of the body
 * that is drawn, else what the last picture showed. */
static float g_seat_fix[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };   /* the lean: from the place in memory to the body, in the car's axes */
static float g_seat_slow[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };  /* the same, followed slowly */
static float g_seat_raw[16];            /* this picture's place, from memory, in camera space */
static float g_seat_own[16];            /* camera space to the seat's, for the car's own pieces */
static unsigned g_seat_raw_frame = ~0u, g_seat_told = ~0u - 9, g_seat_used = ~0u;     /* the body was measured in; a piece of the car was drawn in */
static double g_seat_world[16], g_seat_eye[16];     /* the place in the world, and the camera */
static uint32_t g_seat_mem;             /* where the body's matrix is in the game's memory; 0: not found */
static double g_seat_mem_now[16];
static const float *seat_here;          /* the seat, in the car */

static void seat_unturn(const float *a, float *out)     /* the inverse of a rigid one */
{
    float r[16] = { 0 };
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) r[c * 4 + k] = a[k * 4 + c];
    for (int k = 0; k < 3; k++) r[12 + k] = -(a[k * 4] * a[12] + a[k * 4 + 1] * a[13] + a[k * 4 + 2] * a[14]);
    r[15] = 1;
    memcpy(out, r, sizeof r);
}
/* The same in doubles: kilometres from the course's start, a float's last bit is half a millimetre. */
static void seat_dmul(double *out, const double *a, const double *b)
{
    double r[16];
    for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++) r[c * 4 + k] = a[k] * b[c * 4] + a[4 + k] * b[c * 4 + 1] + a[8 + k] * b[c * 4 + 2] + a[12 + k] * b[c * 4 + 3];
    memcpy(out, r, sizeof r);
}
static void seat_dback(const double *a, double *out)
{
    double r[16] = { 0 };
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) r[c * 4 + k] = a[k * 4 + c];
    for (int k = 0; k < 3; k++) r[12 + k] = -(a[k * 4] * a[12] + a[k * 4 + 1] * a[13] + a[k * 4 + 2] * a[14]);
    r[15] = 1;
    memcpy(out, r, sizeof r);
}
static void seat_square(float *m)       /* rigid again after a blend */
{
    float *x = m, *y = m + 4, *z = m + 8, n;
    n = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]); for (int k = 0; k < 3; k++) z[k] /= n;
    n = y[0] * z[0] + y[1] * z[1] + y[2] * z[2]; for (int k = 0; k < 3; k++) y[k] -= n * z[k];
    n = sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]); for (int k = 0; k < 3; k++) y[k] /= n;
    x[0] = y[1] * z[2] - y[2] * z[1]; x[1] = y[2] * z[0] - y[0] * z[2]; x[2] = y[0] * z[1] - y[1] * z[0];
}
static int seat_small(const float *f, float far_, float turn)   /* a lean, not something else's place */
{
    return fabsf(f[12]) < far_ && fabsf(f[13]) < far_ && fabsf(f[14]) < far_ && f[0] > 1 - turn && f[5] > 1 - turn && f[10] > 1 - turn;
}
static void seat_sit(const float *body, float *out)     /* camera space to the seat of a car that is there */
{
    float s[16]; memcpy(s, body, sizeof s);
    for (int r = 0; r < 3; r++) s[12 + r] += s[r] * seat_here[0] + s[4 + r] * seat_here[1] + s[8 + r] * seat_here[2];
    seat_unturn(s, out);
}

/* ---- finding the body's own matrix ----
 * While the car moves fast enough for a step's difference to show, what the
 * picture measured is looked for among all the game keeps; what goes on being
 * right for forty pictures is it. */
#define SEAT_FROM 0x8264540u
#define SEAT_TO   0x830b000u
static struct { uint32_t at; double now[16]; float off; int good, bad; } g_seat_try[64];
static int g_seat_tries, g_seat_looks; static unsigned g_seat_look_at, g_seat_wrong;
static int seat_read(uint32_t at, double *m)
{
    for (int k = 0; k < 16; k++) { const float v = rdss(at + 4 * (uint32_t)k); if (!(fabsf(v) < 1e7f)) return 0; m[k] = v; }
    return 1;
}
static float seat_off(const double *m, const double *w)     /* how far m is from w, in metres; 9: not at all */
{
    float d = 0;
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) { const float e = (float)fabs(m[c * 4 + k] - w[c * 4 + k]); if (!(e < 0.002f)) return 9; if (e > d) d = e; }
    for (int k = 0; k < 3; k++) { const float e = (float)fabs(m[12 + k] - w[12 + k]); if (!(e < 0.004f)) return 9; if (e > d) d = e; }
    return d;
}
static void seat_search(const double *w, float moved)
{
    if (g_seat_mem) {                   /* still right? */
        if (seat_off(g_seat_mem_now, w) < 9) { g_seat_wrong = 0; return; }
        if (++g_seat_wrong < 10) return;
        fprintf(stderr, "[seat] frame %u: the body has left %#x\n", g_frame, (unsigned)g_seat_mem);
        g_seat_mem = 0; g_seat_wrong = 0; g_seat_tries = 0;
        return;
    }
    if (moved < 0.15f || (fabsf(g_seat_fix[13]) < 0.0015f && fabsf(g_seat_fix[9]) < 0.003f && fabsf(g_seat_fix[1]) < 0.003f)) return;
    if (!g_seat_tries) {
        if (g_seat_looks > 40 || g_frame - g_seat_look_at < (g_seat_looks < 10 ? 20u : 300u)) return;
        g_seat_looks++; g_seat_look_at = g_frame;
        const float x = (float)w[0], p = (float)w[12];
        for (uint32_t a = SEAT_FROM; a + 64 <= SEAT_TO && g_seat_tries < 64; a += 4) {
            const uint32_t at = GVA(a);
            if (!(fabsf(rdss(at) - x) < 0.002f) || !(fabsf(rdss(at + 48) - p) < 0.004f)) continue;
            double m[16];
            if (!seat_read(at, m) || seat_off(m, w) >= 9) continue;
            memset(&g_seat_try[g_seat_tries], 0, sizeof g_seat_try[0]); g_seat_try[g_seat_tries++].at = at;
        }
        if (g_seat_looks == 1 || g_seat_tries) fprintf(stderr, "[seat] frame %u: %d places in memory look like the body\n", g_frame, g_seat_tries);
        return;
    }
    int left = 0, best = -1;
    for (int i = 0; i < g_seat_tries; i++) {
        const float d = seat_off(g_seat_try[i].now, w);
        if (d < 9) { g_seat_try[i].good++; g_seat_try[i].off += d; } else g_seat_try[i].bad++;
        if (g_seat_try[i].bad > 1) continue;
        g_seat_try[left] = g_seat_try[i];
        if (best < 0 || g_seat_try[left].off < g_seat_try[best].off) best = left;
        left++;
    }
    g_seat_tries = left;
    if (best >= 0 && g_seat_try[best].good >= 40) {
        g_seat_mem = g_seat_try[best].at; g_seat_tries = 0;
        memcpy(g_seat_mem_now, g_seat_try[best].now, sizeof g_seat_mem_now);
        fprintf(stderr, "[seat] frame %u: the body is at %#x, %.2f mm off on average\n", g_frame, (unsigned)g_seat_mem, g_seat_try[best].off * 1000 / g_seat_try[best].good);
    }
}

/* The body measured in this picture, camera space. */
static float g_seat_moved;
static void seat_measure(const float *d)
{
    double m[16], back[16], w[16], f[16]; float fix[16];
    if (g_seat_raw_frame != g_frame || g_seat_told == g_frame) return;
    for (int i = 0; i < 16; i++) m[i] = g_seat_raw[i];
    seat_dback(m, back);
    for (int i = 0; i < 16; i++) m[i] = d[i];
    seat_dmul(f, back, m);
    for (int i = 0; i < 16; i++) fix[i] = (float)f[i];
    if (!seat_small(fix, 0.25f, 0.03f)) return;         /* another car's */
    g_seat_told = g_frame;
    seat_dback(g_seat_eye, back); seat_dmul(w, back, m);
    if (g_seat_mem == 0) memcpy(g_seat_fix, fix, sizeof fix);
    seat_search(w, g_seat_moved);
    /* nothing of the car drawn yet: all of it can still go by this */
    if (g_seat_used != g_frame && g_seat_live) { memcpy(g_seat_pose, d, sizeof g_seat_pose); seat_sit(d, g_seat_own); }
}

static unsigned g_seat_body = ~0u - 999;    /* a piece of the body was met in */
static void seat_drawn(const float *mv)     /* the shadow's transform: when no piece of the body tells */
{
    static int about, sure;             /* its axes may face the other way */
    float d[16];
    if (g_seat_raw_frame != g_frame || g_frame - g_seat_body < 60) return;
    for (int c = 0; c < 3; c++) {
        float n = 0; for (int k = 0; k < 3; k++) n += mv[c * 4 + k] * mv[c * 4 + k];
        if (fabsf(n - 1) > 0.02f) return;
    }
    memcpy(d, mv, sizeof d);
    if (sure < 30) {
        const float same = d[8] * g_seat_raw[8] + d[9] * g_seat_raw[9] + d[10] * g_seat_raw[10];
        if (fabsf(same) < 0.7f) return;
        if ((same < 0) == about) sure++; else { about = same < 0; sure = 0; }
    }
    if (about) for (int k = 0; k < 3; k++) { d[k] = -d[k]; d[8 + k] = -d[8 + k]; }
    seat_measure(d);
}

/* Camera space to the seat's. 0: not now - the camera is off somewhere on its
 * own, or the car is on its side, where nobody wants to be inside it. */
static int seat_level(const float *view, const float *seat, const float pos[3], const int16_t turn[3], int again, float *out)
{
    static unsigned rolled, last = ~0u - 9; static int any;
    float car[16], s[16], lean[16]; double raw[16];
    for (int i = 0; i < 3; i++) if (!(fabsf(pos[i]) < 1e7f)) return 0;
    seat_car(pos, turn, car);
    if (car[5] < 0.7f) { rolled = g_frame; any = 1; }
    double now[16]; for (int i = 0; i < 16; i++) { now[i] = car[i]; g_seat_eye[i] = view[i]; }
    if (!again) { const double x = now[12] - g_seat_world[12], y = now[13] - g_seat_world[13], z = now[14] - g_seat_world[14]; g_seat_moved = g_frame - last == 1 ? (float)sqrt(x * x + y * y + z * z) : 0; }
    memcpy(g_seat_world, now, sizeof now);
    seat_dmul(raw, g_seat_eye, now);
    for (int i = 0; i < 16; i++) g_seat_raw[i] = (float)raw[i];
    g_seat_raw_frame = g_frame; seat_here = seat;
    if (!again) {
        for (int i = 0; i < g_seat_tries; i++) if (!seat_read(g_seat_try[i].at, g_seat_try[i].now)) g_seat_try[i].bad += 9;
        if (g_seat_mem) {
            double back[16], f[16]; float fix[16];
            if (seat_read(g_seat_mem, g_seat_mem_now)) {
                seat_dback(now, back); seat_dmul(f, back, g_seat_mem_now);
                for (int i = 0; i < 16; i++) fix[i] = (float)f[i];
                if (seat_small(fix, 0.25f, 0.03f)) memcpy(g_seat_fix, fix, sizeof fix);
            }
        }
        /* a third of a second behind the lean; at once after a gap */
        const float k = g_frame - last > 30 || !seat_small(g_seat_slow, 0.3f, 0.05f) ? 1 : 0.05f;
        for (int i = 0; i < 16; i++) g_seat_slow[i] += (g_seat_fix[i] - g_seat_slow[i]) * k;
        seat_square(g_seat_slow);
        last = g_frame;
    }
    memcpy(lean, g_seat_raw, sizeof lean);
    mat_mul(s, lean, g_seat_fix); memcpy(g_seat_pose, s, sizeof s);
    seat_sit(s, g_seat_own);
    mat_mul(s, lean, g_seat_slow);
    if (any && g_frame - rolled < 60) return 0;
    if (s[12] * s[12] + s[13] * s[13] + s[14] * s[14] > 144) return 0;
    seat_sit(s, out);
    return 1;
}

/* ---- the car's own pieces ----
 * Something drawn is the car's when it keeps its place in it from picture to
 * picture; what lies along the road goes by. Both eyes use what the first
 * one found. */
typedef struct { uint32_t key; float at[3]; unsigned frame; int kept, own, still; float m[16], in[16]; } SeatPiece;     /* m: as last drawn; in: its place in the body, still for so many pictures */
static float g_seat_true[16]; static unsigned g_seat_true_at = ~0u - 9;    /* the last piece of the body itself */
static SeatPiece g_seat_piece[256][6];
static int g_seat_is_own;               /* the piece being drawn */
static int seat_pose_of(const float *P, float *m);      /* or2_limbs.h: the draw's own space to the camera's */
static int seat_is_own(const float *P, int count, uint32_t offset, GLuint tex)
{
    float m[16], a[3];
    if (!g_seat_live || g_seat_raw_frame != g_frame || !seat_pose_of(P, m)) return 0;
    const float *b = g_seat_pose, d[3] = { m[12] - b[12], m[13] - b[13], m[14] - b[14] };
    for (int k = 0; k < 3; k++) a[k] = d[0] * b[k * 4] + d[1] * b[k * 4 + 1] + d[2] * b[k * 4 + 2];
    if (!(fabsf(a[0]) < 1.6f && a[1] > -1.2f && a[1] < 2.2f && fabsf(a[2]) < 3.2f)) return 0;
    const uint32_t key = ((uint32_t)count * 2654435761u) ^ (offset * 40503u) ^ ((uint32_t)tex * 69069u);
    SeatPiece *row = g_seat_piece[key >> 24], *p = NULL, *old = row;
    float near_ = 0.10f;
    for (int i = 0; i < 6; i++) {
        SeatPiece *q = &row[i];
        if (g_frame - q->frame > g_frame - old->frame) old = q;
        if (q->key != key || g_frame - q->frame > 3 || (!g_replaying && q->frame == g_frame && q->kept)) continue;
        const float far_ = fabsf(q->at[0] - a[0]) + fabsf(q->at[1] - a[1]) + fabsf(q->at[2] - a[2]);
        if (far_ < near_) { near_ = far_; p = q; }
    }
    if (g_replaying || g_seat_again) return p && p->own;
    if (!p) { p = old; p->key = key; p->kept = 0; p->own = 0; p->still = 0; }
    else {
        if (p->kept < 100) p->kept++;
        if (p->own && p->frame == g_seat_true_at) {     /* where it was in the body, now that both are known */
            float inv[16], in[16]; int same = 1;
            seat_unturn(g_seat_true, inv); mat_mul(in, inv, p->m);
            for (int k = 0; k < 16; k++) if (fabsf(in[k] - p->in[k]) > 0.0008f) same = 0;
            if (same) p->still++; else { p->still = 0; memcpy(p->in, in, sizeof in); }
        } else p->still = 0;
    }
    memcpy(p->at, a, sizeof a); p->frame = g_frame; memcpy(p->m, m, sizeof m);
    p->own = p->kept >= 4;
    if (p->own) {
        float inv[16], A[16];
        if (g_seat_used != g_frame && g_seat_told != g_frame && p->still >= 20) {   /* fixed to the body, and drawn before it: as it is, so is the body */
            seat_unturn(p->in, inv); mat_mul(A, m, inv); seat_measure(A);
        }
        if (g_seat_true_at != g_frame) {
            seat_unturn(g_seat_pose, inv); mat_mul(A, inv, m);
            if (seat_small(A, 0.04f, 0.002f)) { g_seat_body = g_seat_true_at = g_frame; memcpy(g_seat_true, m, sizeof m); seat_measure(m); }
        }
    }
    if (p->own) g_seat_used = g_frame;
    return p->own;
}

static int seat_try(const float *view, float *out)
{
    static float pos[3]; static int16_t turn[3];
    const uint32_t car = GVA(0x8279da0);
    if (!g_seat_again) for (int i = 0; i < 3; i++) { pos[i] = rdss(car + 24 + 4 * i); turn[i] = (int16_t)rd16(car + 48 + 2 * i); }
    int ok = seat_level(view, seat_now(), pos, turn, g_seat_again, out);
    static int told;
    if (ok && !told) { told = 1; fprintf(stderr, "[seat] frame %u: car %u at %.2f %.2f %.2f from the camera\n", g_frame, rd32(GVA(0x8304048)), g_seat_pose[12], g_seat_pose[13], g_seat_pose[14]); }
    return ok;
}

/* A nearer cut than the game's, so the driver's own head is not in the way:
 * the same far end, another near one. */
static int limb_head_off(void);
static void seat_clip(float *p10, float *p14)
{
    if (!g_seat_live || *p10 >= -1 || *p14 >= 0) return;
    const float f = *p14 / (*p10 + 1), n = g_seat_live == SEAT_INSIDE && limb_head_off() && g_seat_near > 0.10f ? 0.10f : g_seat_near;   /* no head to cut away */
    if (!(f > 10)) return;
    *p10 = -(f + n) / (f - n); *p14 = -2 * f * n / (f - n);
}

static int g_seat_next, g_seat_pass;       /* the view button was pressed; pictures left of the game's own */

/* A press that began in a race is ours to its end, one from a menu the game's. */
static int g_view_was, g_view_ours;
int stereo_vr_view(int down)
{
#define was g_view_was
#define ours g_view_ours
    if (down && !was) { ours = g_vr_world; if (ours) g_seat_next = 1; }
    was = down;
    if (down && ours) down = 0;
#undef was
#undef ours
    return down || (g_seat_pass > 0 && g_vr_world);
}

/* A menu is closing: a view button still held was pressed in there. */
void stereo_vr_view_spent(void) { g_view_was = g_view_ours = 1; g_seat_next = 0; }

/* ---- for Pit stop ---- */
static float g_seats_before[SEAT_VIEWS][SEAT_CARS][3];
static int g_seat_on_before;
int  stereo_vr_menu(void) { return g_or2 && vr.wanted; }
void stereo_seat_begin(void) { memcpy(g_seats_before, g_seats, sizeof g_seats); g_seat_on_before = g_seat_on; }
void stereo_seat_end(int keep)
{
    if (!keep) { memcpy(g_seats, g_seats_before, sizeof g_seats); g_seat_on = g_seat_on_before; }
    seat_save();
}
void stereo_seat_view(int d) { g_seat_on = (g_seat_on + SEAT_VIEWS + d) % SEAT_VIEWS; }
void stereo_seat_keep(void) { seat_save(); }
void stereo_seat_reset(void) { memcpy(seat_now(), seat_usual[g_seat_on], sizeof seat_usual[0]); }
/* Where the view is, in metres from where it starts out. */
void stereo_seat_get(int *view, float at[3])
{
    const float *s = seat_now();
    *view = g_seat_on;
    for (int i = 0; i < 3; i++) at[i] = s[i] - seat_usual[g_seat_on][i];
}
void stereo_seat_move(const float d[3])
{
    static const float low[2][3] = { { -2, -1.5f, -6 }, { -1.2f, 0.2f, -3 } }, high[2][3] = { { 2, 2, 3 }, { 1.2f, 2.2f, 2 } };
    float *s = seat_now();
    const int k = g_seat_on != SEAT_REAR;
    for (int i = 0; i < 3; i++) { s[i] += d[i]; if (s[i] < low[k][i]) s[i] = low[k][i]; if (s[i] > high[k][i]) s[i] = high[k][i]; }
}

static void seat_poll(void)
{
    typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } Pad;
    typedef DWORD (WINAPI *GetState)(DWORD, void *);
    static GetState get; static int looked, was, key, spoiled, moved; static unsigned since;
    if (!looked) {
        looked = 1;
        HMODULE m = LoadLibraryW(L"xinput1_4.dll");
        if (m) get = (GetState)(void *)GetProcAddress(m, "XInputGetState");
    }
    Pad p = { 0 };
    for (DWORD i = 0; get && i < 2; i++) { Pad q = { 0 }; if (!get(i, &q) && (q.buttons || !i)) p = q; if (p.buttons & 0x80) break; }
    const int down = (p.buttons & 0x80) != 0, end = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
    int flip = (end && !key) || g_seat_next;
    key = end; g_seat_next = 0;
    if (g_seat_pass > 0) g_seat_pass--;
    float d[3] = { 0 };
    if (down && !was) { since = g_frame; spoiled = 0; }
    if (down && (p.buttons & 0x40)) spoiled = 1;            /* both sticks: a marked picture */
    if (!down && was && !spoiled && g_frame - since <= 20) g_seat_pass = 5;
    was = down;
    if (g_vr_world) {
#define KEY(k) ((GetAsyncKeyState(k) & 0x8000) != 0)
        d[0] += KEY(VK_NUMPAD6) - KEY(VK_NUMPAD4); d[2] += KEY(VK_NUMPAD2) - KEY(VK_NUMPAD8); d[1] += KEY(VK_NUMPAD9) - KEY(VK_NUMPAD3);
#undef KEY
        if (flip) { g_seat_on = (g_seat_on + 1) % SEAT_VIEWS; vr.recentre = 1; seat_save(); fprintf(stderr, "[seat] frame %u: %s\n", g_frame, seat_name[g_seat_on]); }
    }
    if (g_vr_world && (d[0] || d[1] || d[2])) {
        for (int i = 0; i < 3; i++) d[i] *= 0.004f;
        stereo_seat_move(d);
        moved = 1;
    } else if (moved) {
        moved = 0; seat_save();
        const float *s = seat_now();
        fprintf(stderr, "[seat] %s, car %u: %.3f %.3f %.3f\n", seat_name[g_seat_on], rd32(GVA(0x8304048)), s[0], s[1], s[2]);
    }
}
