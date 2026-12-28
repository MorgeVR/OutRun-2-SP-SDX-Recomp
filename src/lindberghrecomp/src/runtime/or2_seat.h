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

/* The car as it is drawn, camera space, from its shadow's own transform. The
 * place in memory can be a step ahead of the picture - a metre and more at
 * speed - and leaves out how the body leans. What lies between the two, in
 * the car's axes, hardly changes from one picture to the next: the last
 * picture's is put on top of this one's. */
static float g_seat_fix[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
static float g_seat_raw[16];            /* this picture's, from memory */
static unsigned g_seat_raw_frame = ~0u;

static void seat_unturn(const float *a, float *out)     /* the inverse of a rigid one */
{
    float r[16] = { 0 };
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) r[c * 4 + k] = a[k * 4 + c];
    for (int k = 0; k < 3; k++) r[12 + k] = -(a[k * 4] * a[12] + a[k * 4 + 1] * a[13] + a[k * 4 + 2] * a[14]);
    r[15] = 1;
    memcpy(out, r, sizeof r);
}

static void seat_drawn(const float *mv)
{
    static int about, sure;             /* its axes may face the other way */
    float d[16], inv[16];
    if (g_seat_raw_frame != g_frame) return;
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
    float far_ = 0; for (int k = 0; k < 3; k++) far_ += (d[12 + k] - g_seat_raw[12 + k]) * (d[12 + k] - g_seat_raw[12 + k]);
    if (!(far_ < 16)) return;           /* another car's */
    seat_unturn(g_seat_raw, inv);
    mat_mul(g_seat_fix, inv, d);
}

/* Camera space to the seat's. 0: not now - the camera is off somewhere on its
 * own, or the car is on its side, where nobody wants to be inside it. */
static int seat_level(const float *view, const float *seat, const float pos[3], const int16_t turn[3], float *out)
{
    static unsigned rolled; static int any;
    float car[16], s[16];
    for (int i = 0; i < 3; i++) if (!(fabsf(pos[i]) < 1e7f)) return 0;
    seat_car(pos, turn, car);
    if (car[5] < 0.7f) { rolled = g_frame; any = 1; }
    mat_mul(s, view, car);
    memcpy(g_seat_raw, s, sizeof s); g_seat_raw_frame = g_frame;
    mat_mul(s, s, g_seat_fix);
    memcpy(g_seat_pose, s, sizeof s);
    if (any && g_frame - rolled < 60) return 0;
    if (s[12] * s[12] + s[13] * s[13] + s[14] * s[14] > 144) return 0;
    for (int r = 0; r < 3; r++) s[12 + r] += s[r] * seat[0] + s[4 + r] * seat[1] + s[8 + r] * seat[2];
    seat_unturn(s, out);
    return 1;
}

static int g_seat_again;                /* a picture drawn once more: the car stays where it was drawn, not where it has got to */

static int seat_try(const float *view, float *out)
{
    static float pos[3]; static int16_t turn[3];
    const uint32_t car = GVA(0x8279da0);
    if (!g_seat_again) for (int i = 0; i < 3; i++) { pos[i] = rdss(car + 24 + 4 * i); turn[i] = (int16_t)rd16(car + 48 + 2 * i); }
    int ok = seat_level(view, seat_now(), pos, turn, out);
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
