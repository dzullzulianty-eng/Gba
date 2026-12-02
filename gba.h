#ifndef MINICRAFT_TEST_GBA_H
#define MINICRAFT_TEST_GBA_H
#include <stdint.h>
typedef uint16_t u16;
#define IRQ_VBLANK 1
#define MODE_3 3
#define BG2_ENABLE 0x400
#define KEY_A (1u << 0)
#define KEY_B (1u << 1)
#define KEY_SELECT (1u << 2)
#define KEY_START (1u << 3)
#define KEY_RIGHT (1u << 4)
#define KEY_LEFT (1u << 5)
#define KEY_UP (1u << 6)
#define KEY_DOWN (1u << 7)
#define KEY_R (1u << 8)
#define KEY_L (1u << 9)
void irqInit(void);
void irqEnable(int irq);
void VBlankIntrWait(void);
void SetMode(int mode);
void scanKeys(void);
u16 keysHeld(void);
u16 keysDown(void);
#endif
