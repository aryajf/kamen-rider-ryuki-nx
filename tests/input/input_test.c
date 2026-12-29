/* The console's controller mapping, run on a PC:
 *   gcc -D__SWITCH__ -Itests/input tests/input/input_test.c -o /tmp/input_test && /tmp/input_test */
#include "../../src/krr_input.c"
FakePad g_fake[9];
HidVibrationValue g_motor[9][2];
static int g_percent = 100;
int krr_ui_vibration(void) { return g_percent; }
static int s_bad;
static void is(const char *what, int slot, int want_present, uint16_t want)
{
    uint16_t w = 0xFFFF, dummy;
    if (slot) krr_pad_read(0, &dummy);
    int present = krr_pad_read(slot, &w);
    w = (uint16_t)~w;
    int ok = present == want_present && (!present || w == want);
    if (!ok) s_bad = 1;
    printf("%-4s %-46s P%d present=%d %04x\n", ok ? "ok" : "BAD", what, slot + 1, present, w);
}
#define M JOYSTICK_MAX
static const HidAnalogStickState Z = { 0, 0 };
int main(void)
{
    static const struct { int x, y; uint16_t up, left, right; const char *n; } dir[] = {
        /* stick push as HID reports it: PSX direction upright, on a sideways
         * left Joy-Con, on a sideways right Joy-Con */
        { 0, M, P_UP, P_LEFT, P_RIGHT, "up" }, { M, 0, P_RIGHT, P_UP, P_DOWN, "right" },
        { 0, -M, P_DOWN, P_RIGHT, P_LEFT, "down" }, { -M, 0, P_LEFT, P_DOWN, P_UP, "left" } };
    static const struct { int id; u32 style; const char *name; } full[] = {
        { 8, HidNpadStyleTag_NpadHandheld, "handheld" }, { 0, HidNpadStyleTag_NpadJoyDual, "pair" },
        { 0, HidNpadStyleTag_NpadFullKey, "pro" } };
    char s[80];
    for (int p = 0; p < 3; ++p) {
        memset(g_fake, 0, sizeof g_fake);
        FakePad *f = &g_fake[full[p].id];
        f->style = full[p].style;
        for (int d = 0; d < 4; ++d) {
            f->l = (HidAnalogStickState){ dir[d].x, dir[d].y };
            snprintf(s, sizeof s, "%s left stick %s", full[p].name, dir[d].n);
            is(s, 0, 1, dir[d].up);
        }
        f->l = Z;
        f->buttons = HidNpadButton_X | HidNpadButton_Left | HidNpadButton_ZR;
        is("  X + d-pad left + ZR", 0, 1, P_TRIANGLE | P_LEFT | P_R2);
        is("  no second player", 1, 0, 0);
    }
    /* Two players, one sideways Joy-Con each. */
    memset(g_fake, 0, sizeof g_fake);
    g_fake[0].style = HidNpadStyleTag_NpadJoyLeft;
    g_fake[1].style = HidNpadStyleTag_NpadJoyRight;
    for (int d = 0; d < 4; ++d) {
        g_fake[0].l = (HidAnalogStickState){ dir[d].x, dir[d].y };
        g_fake[1].r = Z;
        snprintf(s, sizeof s, "left Joy-Con stick %s", dir[d].n);
        is(s, 0, 1, dir[d].left);
        is("  the other player does not move", 1, 1, 0);
        g_fake[0].l = Z;
        g_fake[1].r = (HidAnalogStickState){ dir[d].x, dir[d].y };
        snprintf(s, sizeof s, "right Joy-Con stick %s", dir[d].n);
        is(s, 1, 1, dir[d].right);
        is("  the other player does not move", 0, 1, 0);
    }
    g_fake[1].r = Z;
    static const struct { u64 l, r; uint16_t w; const char *n; } btn[] = {
        { HidNpadButton_Left, HidNpadButton_A, P_CROSS, "bottom = cross" },
        { HidNpadButton_Down, HidNpadButton_X, P_CIRCLE, "right = circle" },
        { HidNpadButton_Up, HidNpadButton_B, P_SQUARE, "left = square" },
        { HidNpadButton_Right, HidNpadButton_Y, P_TRIANGLE, "top = triangle" },
        { HidNpadButton_LeftSL, HidNpadButton_RightSL, P_L1, "SL = L1" },
        { HidNpadButton_LeftSR, HidNpadButton_RightSR, P_R1, "SR = R1" },
        { HidNpadButton_L, HidNpadButton_R, P_L2, "L/R = L2" },
        { HidNpadButton_ZL, HidNpadButton_ZR, P_R2, "ZL/ZR = R2" },
        { HidNpadButton_StickL, HidNpadButton_StickR, P_SELECT, "stick click = select" } };
    for (size_t i = 0; i < sizeof btn / sizeof btn[0]; ++i) {
        g_fake[0].buttons = btn[i].l; g_fake[1].buttons = btn[i].r;
        is(btn[i].n, 0, 1, btn[i].w);
        is(btn[i].n, 1, 1, btn[i].w);
    }
    g_fake[0].buttons = HidNpadButton_Minus; g_fake[1].buttons = 0;
    is("MINUS = start", 0, 1, P_START);
    if (krr_input_combo()) { s_bad = 1; puts("BAD  MINUS alone opens the menu"); }
    g_fake[1].buttons = HidNpadButton_Plus; krr_input_ui();
    if (!krr_input_combo()) { s_bad = 1; puts("BAD  MINUS + PLUS on two Joy-Cons: no menu"); }
    g_fake[0].buttons = HidNpadButton_Minus | HidNpadButton_StickL; g_fake[1].buttons = 0; krr_input_ui();
    if (!krr_input_combo()) { s_bad = 1; puts("BAD  one Joy-Con cannot open the menu"); }
    g_fake[0].buttons = 0;
    /* A Joy-Con drops out and comes back. */
    g_fake[1].style = 0; is("player 2 disconnected", 1, 0, 0);
    g_fake[1].style = HidNpadStyleTag_NpadJoyRight; g_fake[1].buttons = HidNpadButton_A;
    is("player 2 back", 1, 1, P_CROSS);
    /* The console with its Joy-Cons on, plus one wireless pad. */
    memset(g_fake, 0, sizeof g_fake);
    g_fake[8].style = HidNpadStyleTag_NpadHandheld; g_fake[8].buttons = HidNpadButton_A;
    g_fake[0].style = HidNpadStyleTag_NpadFullKey; g_fake[0].buttons = HidNpadButton_B;
    is("handheld is player 1", 0, 1, P_CIRCLE);
    is("the wireless pad is player 2", 1, 1, P_CROSS);
    /* Rumble: each player's motors on the controller that player holds. */
#define MOTOR(what, id, low, high) do { int ok = (g_motor[id][0].amp_low > 0) == (low) && (g_motor[id][0].amp_high > 0) == (high); \
    if (!ok) s_bad = 1; printf("%-4s rumble: %s\n", ok ? "ok" : "BAD", what); } while (0)
    memset(g_fake, 0, sizeof g_fake);
    g_fake[0].style = HidNpadStyleTag_NpadJoyLeft; g_fake[1].style = HidNpadStyleTag_NpadJoyRight; krr_input_ui();
    krr_rumble(0, 0, 200); krr_rumble(1, 0, 0);
    MOTOR("player 1's left Joy-Con, large motor", 0, 1, 0);
    MOTOR("player 2's Joy-Con stays still", 1, 0, 0);
    krr_rumble(0, 0, 0); krr_rumble(1, 1, 0);
    MOTOR("player 1's Joy-Con stops", 0, 0, 0);
    MOTOR("player 2's right Joy-Con, small motor", 1, 1, 1);
    rumble_stop();
    MOTOR("the menu stops it", 1, 0, 0);
    g_percent = 0; krr_rumble(1, 1, 0);
    MOTOR("0 % is off", 1, 0, 0);
    rumble_stop(); g_percent = 30;
    memset(g_fake, 0, sizeof g_fake);
    g_fake[8].style = HidNpadStyleTag_NpadHandheld; krr_input_ui(); krr_rumble(0, 1, 255);
    MOTOR("handheld", 8, 1, 1);
    puts(s_bad ? "FAILED" : "all passed");
    return s_bad;
}
