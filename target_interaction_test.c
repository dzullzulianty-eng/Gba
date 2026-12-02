/* Host-side behavior test. This is not a GBA emulator. */
#include <stdio.h>
#include <stdint.h>

static uint16_t testHeld = 0;
static uint16_t testDown = 0;
void irqInit(void) { }
void irqEnable(int irq) { (void)irq; }
void VBlankIntrWait(void) { }
void SetMode(int mode) { (void)mode; }
void scanKeys(void) { }
uint16_t keysHeld(void) { return testHeld; }
uint16_t keysDown(void) { return testDown; }

#define main minicraft_stage3_embedded_main
#include "../source/main.c"
#undef main

int main(void) {
    int ground, y, z;
    TargetInfo target;

    init_tables();
    generate_world();
    playerX = 16.5f;
    playerZ = 26.5f;
    cameraAngle = 0;
    cameraPitchQ14 = 0;

    ground = ground_height_at(16, 26);
    y = ground + 1;
    if (y <= 0 || y >= WORLD_Y) return 10;

    /* Create a known empty line and place a test target three cells forward. */
    for (z = 23; z <= 26; ++z) voxels[y][z][16] = BLOCK_AIR;
    voxels[y][23][16] = BLOCK_WOOD;

    target = trace_center_target();
    if (!target.found || target.hitX != 16 || target.hitY != y ||
        target.hitZ != 23 || target.placeZ != 24) {
        fprintf(stderr, "FAIL: target raycast did not return expected hit/adjacent cell\n");
        return 11;
    }

    mine_target_block();
    if (block_at(16, y, 23) != BLOCK_AIR) {
        fprintf(stderr, "FAIL: mining did not clear target voxel\n");
        return 12;
    }

    voxels[y][23][16] = BLOCK_WOOD;
    selectedBlockSlot = 0; /* grass */
    place_selected_block();
    if (block_at(16, y, 24) != BLOCK_GRASS) {
        fprintf(stderr, "FAIL: placement did not put selected block in adjacent cell\n");
        return 13;
    }

    puts("PASS: target raycast, mining, and adjacent placement");
    return 0;
}
