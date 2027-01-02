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
/* Where the car is. Its place in memory (raw) is the picture's own, to the
 * millimetre, and runs smoothly along the road. What the game draws of it
 * quivers about that place: most of the car by several millimetres and half a
 * degree, other in every picture, and not all of its parts alike. From a seat
 * inside, half a metre off, that is a cabin that shakes and comes apart.
 * So every part that keeps its place in the car is drawn at the middle of its
 * own quiver (seat_is_own): found over the last second, still to the eye, and
 * together as they were modelled. Parts that move on their own - the wheel,
 * people - keep their movement and lose the quiver, which the body's best
 * known part tells in this very picture. The world goes by raw and the body's
 * slow lean, which is taken out of both. */
static float g_seat_slow[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };  /* the body's lean in the car's axes, slowly */
static float g_seat_raw[16], g_seat_back[16];       /* this picture's place, in camera space; and its inverse */
static float g_seat_sat[16];            /* camera space to the seat's, for the world */
static float g_seat_own[16];            /* camera space to the seat's, for the piece being drawn */
static unsigned g_seat_raw_frame = ~0u;
static const float *seat_here;          /* the seat, in the car */
static struct { unsigned pictures, still, loose, early; float quiver, left, moved; } g_seat_sum;     /* for the log */

static void seat_unturn(const float *a, float *out)     /* the inverse of a rigid one */
{
    float r[16] = { 0 };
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
static const float seat_same[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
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

/* ---- the car's own pieces ----
 * Something drawn is the car's when it keeps its place in it from picture to
 * picture; what lies along the road goes by. Both eyes use what the first
 * one found. */
typedef struct {
    uint32_t key; float at[3]; unsigned frame; int kept, own;
    int moves, far_, near_;     /* it moves on its own: a wheel, an arm; pictures in a row it was off its middle, and at it */
    float mid[16];              /* the middle of its quiver, in the car's axes */
    float amp;                  /* how far it quivers, metres */
    float ease[3], rate[3]; int eased;  /* a moving one's place, when nothing tells the quiver yet */
    float T[16];                /* camera space to the seat's, as drawn */
} SeatPiece;
static SeatPiece g_seat_piece[256][6];
static int g_seat_is_own;               /* the piece being drawn */
static const SeatPiece *g_seat_ref; static uint32_t g_seat_ref_key;     /* the body's best known part, and the last picture's */
static float g_seat_calm[16]; static unsigned g_seat_calm_at = ~0u - 9; static float g_seat_calm_amp;   /* what takes the quiver out, in the car's axes */
static int seat_pose_of(const float *P, float *m);      /* or2_limbs.h: the draw's own space to the camera's */
static float seat_bend(const float *a, const float *b)  /* the largest difference of two turns */
{
    float most = 0;
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) { const float d = fabsf(a[c * 4 + k] - b[c * 4 + k]); if (d > most) most = d; }
    return most;
}
static float seat_gap(const float *a, const float *b) { const float x = a[12] - b[12], y = a[13] - b[13], z = a[14] - b[14]; return sqrtf(x * x + y * y + z * z); }
static int seat_is_own(const float *P, int count, uint32_t offset, GLuint tex)
{
    float m[16], R[16];
    (void)tex;                  /* not its picture: one that has none wears the last thing's */
    if (!g_seat_live || g_seat_raw_frame != g_frame || !seat_pose_of(P, m)) return 0;
    mat_mul(R, g_seat_back, m);
    const float *a = R + 12;
    if (!(fabsf(a[0]) < 1.6f && a[1] > -1.2f && a[1] < 2.2f && fabsf(a[2]) < 3.2f)) return 0;
    const uint32_t key = ((uint32_t)count * 2654435761u) ^ (offset * 40503u);
    SeatPiece *row = g_seat_piece[key >> 24], *p = NULL, *old = row; int moves = 0;
    float near_ = 0.10f;
    for (int i = 0; i < 6; i++) {
        SeatPiece *q = &row[i];
        if (g_frame - q->frame > g_frame - old->frame) old = q;
        if (q->key == key && q->kept > 60) moves |= q->moves;
        if (q->key != key || g_frame - q->frame > 3 || (!g_replaying && !g_seat_again && q->frame == g_frame && q->kept)) continue;
        const float far_ = fabsf(q->at[0] - a[0]) + fabsf(q->at[1] - a[1]) + fabsf(q->at[2] - a[2]);
        if (far_ < near_) { near_ = far_; p = q; }
    }
    if (g_replaying || g_seat_again) { if (!p || !p->own) return 0; memcpy(g_seat_own, p->T, sizeof g_seat_own); return 1; }
    if (!p) { p = old; memset(p, 0, sizeof *p); p->key = key; p->moves = moves; }
    else if (p->kept < 1000) p->kept++;
    memcpy(p->at, a, sizeof p->at); p->frame = g_frame; p->own = p->kept >= 4;
    if (!p->kept) memcpy(p->mid, R, sizeof R);
    float was[16], inv[16], calm[16]; memcpy(was, p->mid, sizeof was);
    const float bend = seat_bend(R, was), gap = seat_gap(R, was);
    {   /* on its own? a turn the body does not share */
        /* (the middle follows at 0.05 at most, so a wheel being turned stays that far off it, and the body does not) */
        const int known = g_seat_calm_at == g_frame && g_seat_ref != p;
        const float shared = known ? fmaxf(seat_bend(g_seat_calm, seat_same), seat_gap(g_seat_calm, seat_same)) : 0;
        const float off = fmaxf(bend, gap);
        if (off > 0.035f && off > 2 * shared) { p->near_ = 0; if (++p->far_ >= (known ? 4 : 15)) p->moves = 1; }
        else { p->far_ = 0; if (off < 0.02f) { if (++p->near_ > 240) p->moves = 0; } else p->near_ = 0; }      /* a crash throws everything about, once */
    }
    {   /* the middle: the mean at first, then slowly; never further off than a lean can be */
        float k = 1.0f / (p->kept + 1); if (k < 0.02f) k = 0.02f;
        if (gap > 0.05f && 1 - 0.05f / gap > k) k = 1 - 0.05f / gap;
        if (bend > 0.05f && 1 - 0.05f / bend > k) k = 1 - 0.05f / bend;
        for (int i = 0; i < 16; i++) p->mid[i] += (R[i] - p->mid[i]) * k;
        seat_square(p->mid);
        p->amp += (gap + 0.5f * bend - p->amp) * (p->kept < 30 ? 0.2f : 0.03f);
    }
    if (!p->own) return 0;
    if (!p->moves) {
        seat_unturn(R, inv); mat_mul(calm, was, inv);           /* from where it is to its middle */
        if (p->kept >= 30 && (g_seat_calm_at != g_frame || p->amp > g_seat_calm_amp * 1.2f)) {
            memcpy(g_seat_calm, calm, sizeof calm); g_seat_calm_at = g_frame; g_seat_calm_amp = p->amp; g_seat_ref = p;
        }
        g_seat_sum.still++; if (gap > g_seat_sum.quiver) g_seat_sum.quiver = gap;
    } else if (g_seat_calm_at == g_frame) { memcpy(calm, g_seat_calm, sizeof calm); p->eased = 0; g_seat_sum.loose++; }
    else {      /* drawn before any part of the body: its place eased, more the slower it goes */
        memcpy(calm, seat_same, sizeof calm);
        if (!p->eased) { memcpy(p->ease, a, 12); memset(p->rate, 0, 12); p->eased = 1; }
        for (int i = 0; i < 3; i++) {
            const float v = a[i] - p->ease[i]; p->rate[i] += (v - p->rate[i]) * 0.1f;
            float k = 0.04f + 40 * fabsf(p->rate[i]); if (k > 0.8f) k = 0.8f;
            p->ease[i] += v * k; calm[12 + i] = p->ease[i] - a[i];
        }
        g_seat_sum.early++;
    }
    mat_mul(p->T, calm, g_seat_back);           /* camera space to the car's, calmed */
    mat_mul(p->T, g_seat_raw, p->T);            /* back, and on to the seat */
    mat_mul(p->T, g_seat_sat, p->T);
    if (!p->moves) {        /* what is left of it, as the player sees it */
        static float last[16]; static unsigned at = ~0u - 9; static uint32_t of; float s[16]; mat_mul(s, p->T, m);
        if (p == g_seat_ref) { if (at == g_frame - 1 && of == key) { const float d = seat_gap(s, last); if (d > g_seat_sum.left) g_seat_sum.left = d; } memcpy(last, s, sizeof last); at = g_frame; of = key; }
    }
    memcpy(g_seat_own, p->T, sizeof g_seat_own);
    return 1;
}
static void seat_drawn(const float *mv) { (void)mv; }

/* Camera space to the seat's. 0: not now - the camera is off somewhere on its
 * own, or the car is on its side, where nobody wants to be inside it. */
static int seat_level(const float *view, const float *seat, const float pos[3], const int16_t turn[3], int again, float *out)
{
    static unsigned rolled, last = ~0u - 9; static int any;
    float car[16], s[16]; double eye_car[16];
    for (int i = 0; i < 3; i++) if (!(fabsf(pos[i]) < 1e7f)) return 0;
    seat_car(pos, turn, car);
    if (car[5] < 0.7f) { rolled = g_frame; any = 1; }
    /* in doubles: kilometres from the course's start, a float's last bit is half a millimetre */
    for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++) eye_car[c * 4 + k] = (double)view[k] * car[c * 4] + (double)view[4 + k] * car[c * 4 + 1] + (double)view[8 + k] * car[c * 4 + 2] + (double)view[12 + k] * car[c * 4 + 3];
    for (int i = 0; i < 16; i++) g_seat_raw[i] = (float)eye_car[i];
    seat_unturn(g_seat_raw, g_seat_back);
    g_seat_raw_frame = g_frame; seat_here = seat;
    if (!again) {
        if (++g_seat_sum.pictures == 600) {
            fprintf(stderr, "[seat] frame %u: parts held still %.1f a picture, moving %.1f, moving before the body %.1f; the game shook them by up to %.1f mm, %.2f mm left\n",
                    g_frame, g_seat_sum.still / 600.f, g_seat_sum.loose / 600.f, g_seat_sum.early / 600.f, g_seat_sum.quiver * 1000, g_seat_sum.left * 1000);
            memset(&g_seat_sum, 0, sizeof g_seat_sum);
        }
        /* the lean: the same part's middle as in the last picture, or gently over to another's */
        if (g_seat_ref && g_frame - g_seat_ref->frame <= 3 && g_seat_ref->own && !g_seat_ref->moves) {
            const int same = g_seat_ref->key == g_seat_ref_key && g_frame - last <= 3 && seat_bend(g_seat_slow, g_seat_ref->mid) < 0.004f && seat_gap(g_seat_slow, g_seat_ref->mid) < 0.004f;
            const float k = g_frame - last > 30 ? 1 : same ? 1 : 0.1f;
            if (seat_small(g_seat_ref->mid, 0.15f, 0.02f)) { for (int i = 0; i < 16; i++) g_seat_slow[i] += (g_seat_ref->mid[i] - g_seat_slow[i]) * k; seat_square(g_seat_slow); }
            g_seat_ref_key = g_seat_ref->key;
        }
        last = g_frame;
    }
    mat_mul(s, g_seat_raw, g_seat_slow); memcpy(g_seat_pose, s, sizeof s);
    seat_sit(s, g_seat_sat); memcpy(g_seat_own, g_seat_sat, sizeof g_seat_own);
    if (any && g_frame - rolled < 60) return 0;
    if (s[12] * s[12] + s[13] * s[13] + s[14] * s[14] > 144) return 0;
    memcpy(out, g_seat_sat, sizeof g_seat_sat);
    return 1;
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
