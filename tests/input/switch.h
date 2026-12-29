/* Just enough of libnx to run the console's half of src/krr_input.c on a PC. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef uint64_t u64; typedef uint32_t u32; typedef int32_t s32; typedef u32 Result;
#define R_SUCCEEDED(r) ((r) == 0)
#define JOYSTICK_MAX 0x7FFF
enum { HidNpadButton_A = 1, HidNpadButton_B = 2, HidNpadButton_X = 4, HidNpadButton_Y = 8,
  HidNpadButton_StickL = 1 << 4, HidNpadButton_StickR = 1 << 5, HidNpadButton_L = 1 << 6, HidNpadButton_R = 1 << 7,
  HidNpadButton_ZL = 1 << 8, HidNpadButton_ZR = 1 << 9, HidNpadButton_Plus = 1 << 10, HidNpadButton_Minus = 1 << 11,
  HidNpadButton_Left = 1 << 12, HidNpadButton_Up = 1 << 13, HidNpadButton_Right = 1 << 14, HidNpadButton_Down = 1 << 15,
  HidNpadButton_StickLLeft = 1 << 16, HidNpadButton_StickLUp = 1 << 17, HidNpadButton_StickLRight = 1 << 18, HidNpadButton_StickLDown = 1 << 19,
  HidNpadButton_StickRLeft = 1 << 20, HidNpadButton_StickRUp = 1 << 21, HidNpadButton_StickRRight = 1 << 22, HidNpadButton_StickRDown = 1 << 23,
  HidNpadButton_LeftSL = 1 << 24, HidNpadButton_LeftSR = 1 << 25, HidNpadButton_RightSL = 1 << 26, HidNpadButton_RightSR = 1 << 27 };
enum { HidNpadStyleTag_NpadFullKey = 1, HidNpadStyleTag_NpadHandheld = 2, HidNpadStyleTag_NpadJoyDual = 4,
  HidNpadStyleTag_NpadJoyLeft = 8, HidNpadStyleTag_NpadJoyRight = 16, HidNpadStyleSet_NpadStandard = 31 };
enum { HidNpadJoyHoldType_Horizontal = 1, HidNpadIdType_No1 = 0, HidNpadIdType_Handheld = 0x20 };
typedef struct { s32 x, y; } HidAnalogStickState;
typedef int HidNpadIdType; typedef u32 HidNpadStyleTag;
#define R_FAILED(r) ((r) != 0)
typedef struct { int id; u32 style; int side; } HidVibrationDeviceHandle;
typedef struct { float amp_low, freq_low, amp_high, freq_high; } HidVibrationValue;
/* What each motor was last told: [npad id, 8 = handheld][left, right]. */
extern HidVibrationValue g_motor[9][2];
static inline Result hidInitializeVibrationDevices(HidVibrationDeviceHandle *h, s32 n, HidNpadIdType id, HidNpadStyleTag style)
{ if (n != (style == 8 || style == 16 ? 1 : 2)) return 1; for (int i = 0; i < n; ++i) h[i] = (HidVibrationDeviceHandle){ id, style, i }; return 0; }
static inline Result hidSendVibrationValues(const HidVibrationDeviceHandle *h, const HidVibrationValue *v, s32 n)
{ for (int i = 0; i < n; ++i) g_motor[h[i].id == 0x20 ? 8 : h[i].id][h[i].side] = v[i]; return 0; }
typedef struct { int id; } PadState;
typedef struct { int player_count; } HidLaControllerSupportResultInfo;
typedef struct { struct { int player_count_min, player_count_max; } hdr; } HidLaControllerSupportArg;
/* What the test holds, by npad id (0..7, 8 = handheld). */
typedef struct { u32 style; u64 buttons; HidAnalogStickState l, r; } FakePad;
extern FakePad g_fake[9];
static inline FakePad *fake(const PadState *p) { return &g_fake[p->id == HidNpadIdType_Handheld ? 8 : p->id]; }
static inline void padConfigureInput(int n, u32 s) { (void)n; (void)s; }
static inline void hidSetNpadJoyHoldType(int t) { (void)t; }
static inline void hidInitializeTouchScreen(void) {}
static inline void padInitialize(PadState *p, int id) { p->id = id; }
static inline void padUpdate(PadState *p) { (void)p; }
static inline bool padIsConnected(const PadState *p) { return fake(p)->style != 0; }
static inline u32 padGetStyleSet(const PadState *p) { return fake(p)->style; }
static inline u64 stick_bits(HidAnalogStickState s, int at)
{ int t = JOYSTICK_MAX / 2; return (u64)((s.x < -t) | (s.y > t) << 1 | (s.x > t) << 2 | (s.y < -t) << 3) << at; }
static inline u64 padGetButtons(const PadState *p) { FakePad *f = fake(p); return f->buttons | stick_bits(f->l, 16) | stick_bits(f->r, 20); }
static inline void hidLaCreateControllerSupportArg(HidLaControllerSupportArg *a) { (void)a; }
static inline Result hidLaShowControllerSupport(HidLaControllerSupportResultInfo *i, HidLaControllerSupportArg *a) { (void)i; (void)a; return 1; }
