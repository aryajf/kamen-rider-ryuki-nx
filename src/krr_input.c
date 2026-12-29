/* Kamen Rider Ryuki: one controller per player, two players.
 *
 * krr_pad_read(slot, &word): 1 = pad present (word = PSX pad word, active low),
 * 0 = nothing plugged in this port, -1 = not handled here (use the runtime's
 * own SDL/keyboard routing).
 *
 * Switch: a player holds a single sideways Joy-Con, a Joy-Con pair, a Pro
 * Controller or the console itself (handheld). HID reports a single Joy-Con's
 * buttons and stick in its upright orientation even with the horizontal hold
 * type (devkitPro's SDL joystick driver maps them the same way), so the
 * sideways rotation is done here.
 *
 * PC: KRR_PAD_FILE names a file of 2 little-endian uint16 pad words plus one
 * presence byte per player, for scripted tests. KRR_PAD_FILE=@ presses buttons
 * by frame number instead: the same game every run, for comparisons. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__SWITCH__) || defined(KRR_DEKO3D)
int krr_ui_vibration(void);
#endif
#ifdef KRR_DEKO3D
#include "krr_menu.h"
#include "host_overlay.h"
#endif

enum { P_SELECT = 1 << 0, P_START = 1 << 3, P_UP = 1 << 4, P_RIGHT = 1 << 5,
       P_DOWN = 1 << 6, P_LEFT = 1 << 7, P_L2 = 1 << 8, P_R2 = 1 << 9,
       P_L1 = 1 << 10, P_R1 = 1 << 11, P_TRIANGLE = 1 << 12,
       P_CIRCLE = 1 << 13, P_CROSS = 1 << 14, P_SQUARE = 1 << 15 };

#define PLAYERS 2
static void rumble_stop(void);

/* The buttons that opened or closed a menu must not reach the game: nothing
 * does until every one has been let go again. 1 = keep the pads released. */
static int menu_gate(int combo, uint16_t any)
{
#ifdef KRR_DEKO3D
    static int block = 1;    /* the press that left the main menu, too */
    if (combo && !krr_menu_ingame_open() && psx_host_pause_push("krr menu")) {
        krr_menu_open_ingame();
        rumble_stop();       /* the game is held: nothing would switch the motors off */
        block = 1;
    }
    if (block && !any && !krr_menu_ingame_open()) block = 0;
    return block;
#else
    (void)combo; (void)any;
    return 0;
#endif
}

#ifdef __SWITCH__
#include <switch.h>

#define NPADS 8                  /* wireless ids; the first two found play */
static PadState s_handheld, s_npad[NPADS];
static int s_ready;

typedef struct { u64 npad; uint16_t psx; } KrrMap;

static uint16_t map_buttons(u64 b, const KrrMap *m, size_t n)
{
    uint16_t held = 0;
    for (size_t i = 0; i < n; ++i)
        if (b & m[i].npad) held |= m[i].psx;
    return held;
}
#define MAP(b, m) map_buttons((b), (m), sizeof(m) / sizeof((m)[0]))

/* Left Joy-Con, rail up: turned a quarter counter-clockwise (up -> left). */
static const KrrMap k_left[] = {
    { HidNpadButton_StickLUp, P_LEFT }, { HidNpadButton_StickLRight, P_UP },
    { HidNpadButton_StickLDown, P_RIGHT }, { HidNpadButton_StickLLeft, P_DOWN },
    { HidNpadButton_Up, P_SQUARE }, { HidNpadButton_Right, P_TRIANGLE },
    { HidNpadButton_Down, P_CIRCLE }, { HidNpadButton_Left, P_CROSS },
    { HidNpadButton_LeftSL, P_L1 }, { HidNpadButton_LeftSR, P_R1 },
    { HidNpadButton_L, P_L2 }, { HidNpadButton_ZL, P_R2 },
    { HidNpadButton_Minus, P_START }, { HidNpadButton_StickL, P_SELECT },
};
/* Right Joy-Con, rail up: turned a quarter clockwise (up -> right). */
static const KrrMap k_right[] = {
    { HidNpadButton_StickRDown, P_LEFT }, { HidNpadButton_StickRLeft, P_UP },
    { HidNpadButton_StickRUp, P_RIGHT }, { HidNpadButton_StickRRight, P_DOWN },
    { HidNpadButton_B, P_SQUARE }, { HidNpadButton_Y, P_TRIANGLE },
    { HidNpadButton_X, P_CIRCLE }, { HidNpadButton_A, P_CROSS },
    { HidNpadButton_RightSL, P_L1 }, { HidNpadButton_RightSR, P_R1 },
    { HidNpadButton_R, P_L2 }, { HidNpadButton_ZR, P_R2 },
    { HidNpadButton_Plus, P_START }, { HidNpadButton_StickR, P_SELECT },
};
static const KrrMap k_full[] = {
    { HidNpadButton_Left | HidNpadButton_StickLLeft, P_LEFT },
    { HidNpadButton_Up | HidNpadButton_StickLUp, P_UP },
    { HidNpadButton_Right | HidNpadButton_StickLRight, P_RIGHT },
    { HidNpadButton_Down | HidNpadButton_StickLDown, P_DOWN },
    { HidNpadButton_Y, P_SQUARE }, { HidNpadButton_X, P_TRIANGLE },
    { HidNpadButton_A, P_CIRCLE }, { HidNpadButton_B, P_CROSS },
    { HidNpadButton_L, P_L1 }, { HidNpadButton_R, P_R1 },
    { HidNpadButton_ZL, P_L2 }, { HidNpadButton_ZR, P_R2 },
    { HidNpadButton_Plus, P_START }, { HidNpadButton_Minus, P_SELECT },
};

static int is_single(const PadState *p)
{
    return !(padGetStyleSet(p) & (HidNpadStyleTag_NpadJoyDual | HidNpadStyleTag_NpadFullKey |
                                  HidNpadStyleTag_NpadHandheld));
}

static uint16_t held_of(const PadState *p)
{
    u64 b = padGetButtons(p);
    if (is_single(p)) {
        u32 style = padGetStyleSet(p);
        if (style & HidNpadStyleTag_NpadJoyLeft) return MAP(b, k_left);
        if (style & HidNpadStyleTag_NpadJoyRight) return MAP(b, k_right);
    }
    return MAP(b, k_full);
}

/* The system's controller screen, where each player picks a sideways Joy-Con.
 * Shown when Start is held for two seconds. */
static void show_controller_screen(void)
{
    HidLaControllerSupportResultInfo info;
    HidLaControllerSupportArg arg;
    hidLaCreateControllerSupportArg(&arg);
    arg.hdr.player_count_min = 0;
    arg.hdr.player_count_max = PLAYERS;
    Result rc = hidLaShowControllerSupport(&info, &arg);
    fprintf(stderr, "[krr] controller screen: 0x%x players=%d\n", rc,
            R_SUCCEEDED(rc) ? info.player_count : -1);
}

static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

/* True once per hold, after `down` has been held for `secs`. */
static int held_for(double *since, int down, double secs)
{
    if (!down) { *since = 0; return 0; }
    if (*since == 0) { *since = now_s(); return 0; }
    if (*since > 0 && now_s() - *since > secs) { *since = -1; return 1; }
    return 0;
}

static uint16_t s_player[PLAYERS];
static uint8_t s_present[PLAYERS];
static int s_combo;

/* Rumble: the PS1 pad's two motors on the controller each player holds. The
 * game switches them, so its own VIBRATION option decides whether they turn. */
static struct { HidNpadIdType id; u32 style; } s_hold[PLAYERS];
static struct { HidVibrationDeviceHandle h[2]; HidNpadIdType id; u32 style; int n; uint8_t small, large; } s_motor[PLAYERS];

static void motor_send(int slot, uint8_t small, uint8_t large)
{
    if (!s_motor[slot].n) return;
    HidVibrationValue v[2];
    v[0].amp_low = (float)large / 255.0f * 0.8f;
    if (small && v[0].amp_low < 0.4f) v[0].amp_low = 0.4f;     /* the game only drives the small motor */
    v[0].freq_low = 160.0f;
    v[0].amp_high = small ? 0.5f : 0.0f;
    const float k = (float)krr_ui_vibration() / 100.0f;       /* the menu's VIBRATION */
    v[0].amp_low *= k; v[0].amp_high *= k;
    v[0].freq_high = 320.0f;
    v[1] = v[0];
    hidSendVibrationValues(s_motor[slot].h, v, s_motor[slot].n);
}

static void rumble_stop(void)
{
    for (int i = 0; i < PLAYERS; ++i) {
        motor_send(i, 0, 0);
        s_motor[i].small = s_motor[i].large = 0;
    }
}

void krr_rumble(int slot, uint8_t small, uint8_t large)
{
    static int hooked;
    if (slot < 0 || slot >= PLAYERS) return;
    if (!hooked) { hooked = 1; atexit(rumble_stop); }
    if (!s_present[slot]) small = large = 0;
    if (s_present[slot] && (s_motor[slot].id != s_hold[slot].id || s_motor[slot].style != s_hold[slot].style)) {
        u32 st = s_hold[slot].style;
        motor_send(slot, 0, 0);
        s_motor[slot].id = s_hold[slot].id; s_motor[slot].style = st;
        s_motor[slot].n = st == HidNpadStyleTag_NpadJoyLeft || st == HidNpadStyleTag_NpadJoyRight ? 1 : 2;
        s_motor[slot].small = s_motor[slot].large = 0;
        Result rc = st ? hidInitializeVibrationDevices(s_motor[slot].h, s_motor[slot].n, s_motor[slot].id, (HidNpadStyleTag)st) : 1;
        if (R_FAILED(rc)) {
            fprintf(stderr, "[krr] rumble P%d: 0x%x\n", slot + 1, rc);
            s_motor[slot].n = 0;
        }
    }
    if (small == s_motor[slot].small && large == s_motor[slot].large) return;
    static int told;
    if (!told) { told = 1; fprintf(stderr, "[krr] rumble in use\n"); }
    s_motor[slot].small = small; s_motor[slot].large = large;
    motor_send(slot, small, large);
}

static double s_preview;
void krr_rumble_preview(void)
{
    for (int i = 0; i < PLAYERS; ++i) { krr_rumble(i, 0, 0); krr_rumble(i, 1, 0); }
    s_preview = now_s() + 0.25;
}

static void player_add(int *n, const PadState *p, HidNpadIdType id)
{
    uint16_t held = held_of(p);
    u32 style = padGetStyleSet(p);
    s_hold[*n].id = id;
    s_hold[*n].style = style & -style;       /* one tag names the device */
    s_player[*n] = held;
    s_present[*n] = 1;
    ++*n;
    /* One Joy-Con has only one of PLUS and MINUS: with the stick pressed in. */
    if (is_single(p) && (held & P_START) && (held & P_SELECT)) s_combo = 1;
}

static void pads_poll(void)
{
    if (!s_ready) {
        s_ready = 1;
        padConfigureInput(NPADS, HidNpadStyleSet_NpadStandard);
        hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
        hidInitializeTouchScreen();
        padInitialize(&s_handheld, HidNpadIdType_Handheld);
        for (int i = 0; i < NPADS; ++i) padInitialize(&s_npad[i], HidNpadIdType_No1 + i);
    }
    if (s_preview > 0 && now_s() > s_preview) { s_preview = 0; rumble_stop(); }
    int n = 0;
    u64 raw = 0;
    memset(s_player, 0, sizeof s_player);
    memset(s_present, 0, sizeof s_present);
    s_combo = 0;
    /* The console's own controls are player 1; wireless controllers follow. */
    padUpdate(&s_handheld);
    if (padIsConnected(&s_handheld)) { raw |= padGetButtons(&s_handheld); player_add(&n, &s_handheld, HidNpadIdType_Handheld); }
    for (int i = 0; i < NPADS; ++i) {
        padUpdate(&s_npad[i]);
        if (n >= PLAYERS || !padIsConnected(&s_npad[i])) continue;
        raw |= padGetButtons(&s_npad[i]);
        player_add(&n, &s_npad[i], HidNpadIdType_No1 + i);
    }
    if ((raw & HidNpadButton_Plus) && (raw & HidNpadButton_Minus)) s_combo = 1;
}

uint16_t krr_input_ui(void) { pads_poll(); return s_player[0] | s_player[1]; }
int krr_input_combo(void) { return s_combo; }

int krr_pad_read(int slot, uint16_t *word)
{
    static double start_since;
    static int last_count = -1, gated;
    if (slot < 0 || slot >= PLAYERS) return 0;
    if (slot == 0) {
        pads_poll();
        int count = s_present[0] + s_present[1];
        if (count != last_count) {
            last_count = count;
            fprintf(stderr, "[krr] %d controller(s) connected\n", count);
        }
        uint16_t any = s_player[0] | s_player[1];
        gated = menu_gate(s_combo, any);
        if (held_for(&start_since, !gated && (any & P_START), 2.0)) show_controller_screen();
    }
    *word = gated ? 0xFFFF : (uint16_t)~s_player[slot];
    return s_present[slot];
}

#else /* PC */

static void rumble_stop(void) {}
void krr_rumble_preview(void) {}
void krr_rumble(int slot, uint8_t small, uint8_t large) { (void)slot; (void)small; (void)large; }
#define PADFILE (PLAYERS * 3)
static uint8_t s_raw[PADFILE];

static uint16_t player_held(int p)
{
    return s_raw[PLAYERS * 2 + p] ? (uint16_t)~(s_raw[p * 2] | s_raw[p * 2 + 1] << 8) : 0;
}

/* 1 = a script drives the pads. */
static int script_poll(int advance)
{
    static const char *path;
    static int state;
    if (!state) { path = getenv("KRR_PAD_FILE"); state = path && *path ? 1 : 2; }
    if (state == 2) return 0;
    if (*path != '@') {
        uint8_t t[PADFILE];
        FILE *f = fopen(path, "rb");
        if (!f) return 1;
        if (fread(t, 1, sizeof t, f) == sizeof t) memcpy(s_raw, t, sizeof t);
        fclose(f);
        return 1;
    }
    static uint32_t polls;
    static const uint16_t press[8] = { P_CIRCLE, P_CROSS, P_CIRCLE, P_START, P_CIRCLE, P_TRIANGLE, P_SQUARE, P_CROSS };
    uint32_t n = polls, h = (n / 12u) * 2654435761u >> 29;
    if (advance) ++polls;
    uint16_t w = n % 12u < 5 ? (uint16_t)~press[n < 1500 ? 0 : h] : 0xFFFF;
    memset(s_raw, 0xFF, PLAYERS * 2);
    s_raw[0] = (uint8_t)w; s_raw[1] = (uint8_t)(w >> 8);
    s_raw[PLAYERS * 2] = 1; s_raw[PLAYERS * 2 + 1] = 0;
    return 1;
}

uint16_t krr_input_ui(void) { return script_poll(0) ? player_held(0) | player_held(1) : 0; }
int krr_input_combo(void)
{
    uint16_t h = player_held(0) | player_held(1);
    return (h & P_START) && (h & P_SELECT);
}

int krr_pad_read(int slot, uint16_t *word)
{
    static int gated;
    if (slot == 0) {
        if (!script_poll(1)) return -1;
        gated = menu_gate(krr_input_combo(), player_held(0) | player_held(1));
    } else if (!getenv("KRR_PAD_FILE")) return -1;
    if (slot < 0 || slot >= PLAYERS) return 0;
    *word = gated ? 0xFFFF : (uint16_t)~player_held(slot);
    return s_raw[PLAYERS * 2 + slot] != 0;
}
#endif
