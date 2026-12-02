/*
 * MiniCraft 3D GBA - Tahap 3
 * Ray-casting voxel 3D DDA dengan fixed-point Q8/Q14 agar lebih sesuai
 * dengan CPU ARM7TDMI GBA yang tidak memiliki FPU.
 */
#include <gba.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#define SCREEN_W       240
#define SCREEN_H       160
#define RENDER_W       60
#define RENDER_H       40
#define WORLD_X        32
#define WORLD_Y        16
#define WORLD_Z        32
#define ANGLE_COUNT    256
#define MAX_RAY_STEPS  42
#define MAX_TARGET_STEPS 20
#define MAX_TARGET_DISTANCE_Q8 (6 * 256)
#define MAX_DISTANCE_Q8 (30 * 256)
#define FOCAL_LENGTH   37.0f
#define Q8_ONE         256
#define Q14_ONE        16384
#define RECIP_ONE      (1L << 22)
#define VRAM16         ((volatile uint16_t *)0x06000000)

#define BLOCK_AIR      0
#define BLOCK_GRASS    1
#define BLOCK_DIRT     2
#define BLOCK_STONE    3
#define BLOCK_WOOD     4
#define BLOCK_LEAVES   5

static uint8_t voxels[WORLD_Y][WORLD_Z][WORLD_X];
static uint8_t surfaceMap[WORLD_Z][WORLD_X];
static uint16_t renderBuffer[RENDER_W * RENDER_H];
static float sinTable[ANGLE_COUNT];
static float cosTable[ANGLE_COUNT];
static int16_t sinQ14[ANGLE_COUNT];
static int16_t cosQ14[ANGLE_COUNT];
static int16_t screenRayXQ14[RENDER_W];
static int16_t screenRayYQ14[RENDER_H];
static int32_t columnDirX[RENDER_W];
static int32_t columnDirZ[RENDER_W];
static int32_t columnDeltaX[RENDER_W];
static int32_t columnDeltaZ[RENDER_W];
static int32_t rowDeltaY[RENDER_H];

static float playerX = 16.5f;
static float playerZ = 26.5f;
static float jumpHeight = 0.0f;
static float jumpVelocity = 0.0f;
static uint8_t cameraAngle = 0;
static bool onGround = true;
static int16_t cameraPitchQ14 = 0; /* negatif = melihat ke bawah */
static uint8_t selectedBlockSlot = 0;
static bool mineLatch = false;
static bool placeLatch = false;

static const uint8_t hotbarBlocks[5] = {
    BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, BLOCK_WOOD, BLOCK_LEAVES
};

typedef struct {
    bool found;
    uint8_t block;
    int hitX, hitY, hitZ;
    int placeX, placeY, placeZ;
    int32_t distanceQ8;
} TargetInfo;

static TargetInfo currentTarget;

static inline uint16_t rgb15(int r, int g, int b) {
    return (uint16_t)((r & 31) | ((g & 31) << 5) | ((b & 31) << 10));
}

static inline int clamp_int(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static inline int32_t abs_i32(int32_t value) {
    return value < 0 ? -value : value;
}

/* Delta jarak antar bidang voxel dalam satuan Q8. */
static int32_t reciprocal_delta_q8(int32_t directionQ14) {
    int32_t magnitude = abs_i32(directionQ14);
    int32_t value;
    if (magnitude < 1) return 1000000L;
    value = RECIP_ONE / magnitude;
    if (value > 1000000L) value = 1000000L;
    return value;
}

static void init_tables(void) {
    int i;
    for (i = 0; i < ANGLE_COUNT; ++i) {
        float angle = ((float)i * 6.28318530718f) / (float)ANGLE_COUNT;
        sinTable[i] = sinf(angle);
        cosTable[i] = cosf(angle);
        sinQ14[i] = (int16_t)(sinTable[i] * (float)Q14_ONE);
        cosQ14[i] = (int16_t)(cosTable[i] * (float)Q14_ONE);
    }
    for (i = 0; i < RENDER_W; ++i) {
        float horizontal = (((float)i + 0.5f) - (float)RENDER_W * 0.5f) / FOCAL_LENGTH;
        screenRayXQ14[i] = (int16_t)(horizontal * (float)Q14_ONE);
    }
    for (i = 0; i < RENDER_H; ++i) {
        float vertical = ((float)RENDER_H * 0.5f - ((float)i + 0.5f)) / FOCAL_LENGTH;
        screenRayYQ14[i] = (int16_t)(vertical * (float)Q14_ONE);
        rowDeltaY[i] = reciprocal_delta_q8(screenRayYQ14[i]);
    }
}

static int terrain_height_formula(int x, int z) {
    int noise = (x * 17 + z * 13 + ((x * z) >> 2)) % 13;
    int ridge = ((x / 7 + z / 9) % 3);
    int height = 3 + (noise / 5) + (ridge == 0 ? 1 : 0);
    if (x < 2 || z < 2 || x >= WORLD_X - 2 || z >= WORLD_Z - 2) height = 2;
    return clamp_int(height, 2, 6);
}

static void build_tree(int x, int z) {
    int base, y, dx, dz;
    if (x < 3 || z < 3 || x >= WORLD_X - 3 || z >= WORLD_Z - 3) return;
    base = (int)surfaceMap[z][x];

    for (y = base + 2; y <= base + 4 && y < WORLD_Y; ++y) {
        int radius = (y == base + 4) ? 1 : 2;
        for (dz = -radius; dz <= radius; ++dz) {
            for (dx = -radius; dx <= radius; ++dx) {
                int tx = x + dx;
                int tz = z + dz;
                if (tx >= 0 && tx < WORLD_X && tz >= 0 && tz < WORLD_Z &&
                    (dx * dx + dz * dz) <= (radius * radius + 1) &&
                    voxels[y][tz][tx] == BLOCK_AIR) {
                    voxels[y][tz][tx] = BLOCK_LEAVES;
                }
            }
        }
    }
    for (y = base; y < base + 4 && y < WORLD_Y; ++y)
        voxels[y][z][x] = BLOCK_WOOD;
}

static void generate_world(void) {
    int x, z, y;
    for (z = 0; z < WORLD_Z; ++z) {
        for (x = 0; x < WORLD_X; ++x) {
            int height = terrain_height_formula(x, z);
            surfaceMap[z][x] = (uint8_t)height;
            for (y = 0; y < height && y < WORLD_Y; ++y) {
                if (y == height - 1) voxels[y][z][x] = BLOCK_GRASS;
                else if (y >= height - 3) voxels[y][z][x] = BLOCK_DIRT;
                else voxels[y][z][x] = BLOCK_STONE;
            }
        }
    }
    build_tree(7, 10);
    build_tree(24, 10);
    build_tree(27, 23);
    build_tree(7, 27);
    build_tree(15, 6);
    build_tree(22, 29);
}

static int ground_height_at(int x, int z) {
    if (x < 0 || z < 0 || x >= WORLD_X || z >= WORLD_Z) return 1;
    return (int)surfaceMap[z][x];
}

static int block_at(int x, int y, int z) {
    if (x < 0 || z < 0 || y < 0 ||
        x >= WORLD_X || z >= WORLD_Z || y >= WORLD_Y) return BLOCK_AIR;
    return (int)voxels[y][z][x];
}

/* Hitung ulang permukaan tanah setelah blok terrain diubah.
   Kayu dan daun tidak ikut dianggap sebagai permukaan tanah. */
static void refresh_surface_column(int x, int z) {
    int y;
    int newHeight = 1;
    if (x < 0 || z < 0 || x >= WORLD_X || z >= WORLD_Z) return;
    for (y = 0; y < WORLD_Y; ++y) {
        int b = (int)voxels[y][z][x];
        if (b == BLOCK_GRASS || b == BLOCK_DIRT || b == BLOCK_STONE)
            newHeight = y + 1;
    }
    surfaceMap[z][x] = (uint8_t)newHeight;
}

/* Raycast dari pusat crosshair. Sel terakhir yang masih kosong menjadi
   lokasi kandidat pemasangan blok yang menempel pada blok sasaran. */
static TargetInfo trace_center_target(void) {
    TargetInfo result;
    int32_t camXQ8 = (int32_t)(playerX * 256.0f);
    int32_t camZQ8 = (int32_t)(playerZ * 256.0f);
    int32_t camYQ8 = (ground_height_at((int)playerX, (int)playerZ) * 256) +
                     (int32_t)(1.55f * 256.0f) + (int32_t)(jumpHeight * 256.0f);
    int32_t dirXQ14 = (int32_t)sinQ14[cameraAngle];
    int32_t dirYQ14 = (int32_t)cameraPitchQ14;
    int32_t dirZQ14 = -(int32_t)cosQ14[cameraAngle];
    int mapX = camXQ8 >> 8;
    int mapY = camYQ8 >> 8;
    int mapZ = camZQ8 >> 8;
    int previousX = mapX, previousY = mapY, previousZ = mapZ;
    int stepX = dirXQ14 < 0 ? -1 : 1;
    int stepY = dirYQ14 < 0 ? -1 : 1;
    int stepZ = dirZQ14 < 0 ? -1 : 1;
    int32_t deltaXQ8 = reciprocal_delta_q8(dirXQ14);
    int32_t deltaYQ8 = reciprocal_delta_q8(dirYQ14);
    int32_t deltaZQ8 = reciprocal_delta_q8(dirZQ14);
    int32_t distToX = stepX > 0 ? ((mapX + 1) * 256 - camXQ8) : (camXQ8 - mapX * 256);
    int32_t distToY = stepY > 0 ? ((mapY + 1) * 256 - camYQ8) : (camYQ8 - mapY * 256);
    int32_t distToZ = stepZ > 0 ? ((mapZ + 1) * 256 - camZQ8) : (camZQ8 - mapZ * 256);
    int32_t maxX = (deltaXQ8 * distToX) >> 8;
    int32_t maxY = (deltaYQ8 * distToY) >> 8;
    int32_t maxZ = (deltaZQ8 * distToZ) >> 8;
    int32_t distanceQ8 = 0;
    int i;

    result.found = false;
    result.block = BLOCK_AIR;
    result.hitX = result.hitY = result.hitZ = 0;
    result.placeX = result.placeY = result.placeZ = 0;
    result.distanceQ8 = 0;

    for (i = 0; i < MAX_TARGET_STEPS; ++i) {
        int block = block_at(mapX, mapY, mapZ);
        if (block != BLOCK_AIR) {
            result.found = true;
            result.block = (uint8_t)block;
            result.hitX = mapX; result.hitY = mapY; result.hitZ = mapZ;
            result.placeX = previousX; result.placeY = previousY; result.placeZ = previousZ;
            result.distanceQ8 = distanceQ8;
            return result;
        }

        previousX = mapX; previousY = mapY; previousZ = mapZ;
        if (maxX < maxY && maxX < maxZ) {
            distanceQ8 = maxX; maxX += deltaXQ8; mapX += stepX;
        } else if (maxY < maxZ) {
            distanceQ8 = maxY; maxY += deltaYQ8; mapY += stepY;
        } else {
            distanceQ8 = maxZ; maxZ += deltaZQ8; mapZ += stepZ;
        }
        if (distanceQ8 > MAX_TARGET_DISTANCE_Q8) break;
    }
    return result;
}

static bool player_overlaps_cell(int bx, int by, int bz) {
    int ground = ground_height_at((int)playerX, (int)playerZ);
    float radius = 0.24f;
    bool horizontal = (playerX + radius > (float)bx) &&
                      (playerX - radius < (float)(bx + 1)) &&
                      (playerZ + radius > (float)bz) &&
                      (playerZ - radius < (float)(bz + 1));
    bool vertical = (by >= ground && by <= ground + 1);
    return horizontal && vertical;
}

static void mine_target_block(void) {
    TargetInfo target = trace_center_target();
    int oldBlock;
    if (!target.found) return;
    oldBlock = block_at(target.hitX, target.hitY, target.hitZ);
    if (oldBlock == BLOCK_AIR || target.hitY <= 0) return;
    voxels[target.hitY][target.hitZ][target.hitX] = BLOCK_AIR;
    if (oldBlock == BLOCK_GRASS || oldBlock == BLOCK_DIRT || oldBlock == BLOCK_STONE)
        refresh_surface_column(target.hitX, target.hitZ);
}

static void place_selected_block(void) {
    TargetInfo target = trace_center_target();
    int x, y, z;
    uint8_t block;
    if (!target.found) return;
    x = target.placeX; y = target.placeY; z = target.placeZ;
    if (x < 0 || z < 0 || y <= 0 || x >= WORLD_X || z >= WORLD_Z || y >= WORLD_Y)
        return;
    if (block_at(x, y, z) != BLOCK_AIR || player_overlaps_cell(x, y, z)) return;
    block = hotbarBlocks[selectedBlockSlot];
    voxels[y][z][x] = block;
    if (block == BLOCK_GRASS || block == BLOCK_DIRT || block == BLOCK_STONE)
        refresh_surface_column(x, z);
}

static uint16_t hotbar_color(uint8_t block) {
    switch (block) {
        case BLOCK_GRASS: return rgb15(8, 25, 6);
        case BLOCK_DIRT: return rgb15(20, 12, 5);
        case BLOCK_STONE: return rgb15(17, 18, 20);
        case BLOCK_WOOD: return rgb15(25, 14, 5);
        case BLOCK_LEAVES: return rgb15(5, 23, 6);
        default: return rgb15(31, 31, 31);
    }
}

static void draw_hud(void) {
    int i, x, y;
    uint16_t borderColor = rgb15(25, 25, 25);
    uint16_t targetColor = currentTarget.found ? rgb15(8, 31, 17) : rgb15(31, 31, 31);

    /* Crosshair: hijau saat ada blok yang dapat ditargetkan. */
    renderBuffer[19 * RENDER_W + 29] = targetColor;
    renderBuffer[19 * RENDER_W + 31] = targetColor;
    renderBuffer[18 * RENDER_W + 30] = targetColor;
    renderBuffer[20 * RENDER_W + 30] = targetColor;
    renderBuffer[19 * RENDER_W + 30] = rgb15(31, 31, 31);

    /* Hotbar lima slot sederhana pada bagian bawah gambar. */
    for (y = 34; y < RENDER_H; ++y)
        for (x = 0; x < RENDER_W; ++x)
            renderBuffer[y * RENDER_W + x] = rgb15(2, 3, 5);

    for (i = 0; i < 5; ++i) {
        int left = 15 + i * 6;
        int top = 34;
        uint16_t frameColor = (i == (int)selectedBlockSlot) ? rgb15(31, 28, 8) : borderColor;
        for (x = left; x < left + 5; ++x) {
            renderBuffer[top * RENDER_W + x] = frameColor;
            renderBuffer[(top + 5) * RENDER_W + x] = frameColor;
        }
        for (y = top; y <= top + 5; ++y) {
            renderBuffer[y * RENDER_W + left] = frameColor;
            renderBuffer[y * RENDER_W + left + 4] = frameColor;
        }
        for (y = top + 2; y <= top + 3; ++y)
            for (x = left + 1; x <= left + 3; ++x)
                renderBuffer[y * RENDER_W + x] = hotbar_color(hotbarBlocks[i]);
    }
}

static bool can_move_to(float x, float z) {
    int ix = (int)x;
    int iz = (int)z;
    int oldGround = ground_height_at((int)playerX, (int)playerZ);
    int newGround;
    if (x < 2.2f || z < 2.2f || x >= WORLD_X - 2.2f || z >= WORLD_Z - 2.2f)
        return false;
    newGround = ground_height_at(ix, iz);
    if (newGround - oldGround > 1 || oldGround - newGround > 1) return false;
    if (block_at(ix, newGround, iz) != BLOCK_AIR) return false;
    if (block_at(ix, newGround + 1, iz) != BLOCK_AIR) return false;
    return true;
}

static uint16_t sky_color(int x, int y) {
    int blue = clamp_int(23 + (RENDER_H - y) / 4, 23, 31);
    int green = clamp_int(14 + (RENDER_H - y) / 10, 14, 22);
    if (x >= 46 && x <= 49 && y >= 5 && y <= 8) return rgb15(31, 28, 15);
    if ((x >= 11 && x <= 17 && y >= 8 && y <= 9) ||
        (x >= 36 && x <= 41 && y >= 13 && y <= 14))
        return rgb15(25, 27, 30);
    return rgb15(7, green, blue);
}

static uint16_t block_color(int block, int side, int stepDirection,
                            int32_t hitXQ8, int32_t hitYQ8,
                            int32_t hitZQ8, int32_t distanceQ8) {
    int pattern = (((hitXQ8 >> 5) * 5) + ((hitYQ8 >> 5) * 3) +
                   ((hitZQ8 >> 5) * 7)) & 7;
    int r = 10, g = 10, b = 10;
    int shade;

    switch (block) {
        case BLOCK_GRASS:
            if (side == 2 && stepDirection < 0) {
                r = 7 + (pattern & 1); g = 22 + (pattern & 3); b = 6;
            } else if ((hitYQ8 & 255) > 200) {
                r = 7; g = 22 + (pattern & 1); b = 6;
            } else {
                r = 15 + (pattern & 1); g = 9 + (pattern & 1); b = 4;
            }
            break;
        case BLOCK_DIRT:
            r = 16 + (pattern & 3); g = 9 + (pattern & 1); b = 4;
            break;
        case BLOCK_STONE:
            r = 13 + (pattern & 3); g = 14 + (pattern & 3); b = 16 + (pattern & 3);
            break;
        case BLOCK_WOOD:
            r = 20 + (pattern & 3); g = 11 + (pattern & 1); b = 5;
            if ((((hitXQ8 >> 5) + (hitZQ8 >> 5)) & 3) == 0) { r -= 3; g -= 2; }
            break;
        case BLOCK_LEAVES:
            r = 5 + (pattern & 1); g = 18 + (pattern & 3); b = 5;
            if (pattern == 0) { r += 2; g += 2; }
            break;
        default:
            return rgb15(31, 0, 31);
    }

    if (side == 0) shade = 3;
    else if (side == 1) shade = 1;
    else shade = 0;
    if (side == 2 && stepDirection > 0) shade += 5;
    r -= shade; g -= shade; b -= shade;

    if (distanceQ8 > (14 * 256)) {
        int fog = clamp_int(((distanceQ8 / 256) - 14) * 7 / 10, 0, 8);
        r = (r * (8 - fog) + 8 * fog) / 8;
        g = (g * (8 - fog) + 15 * fog) / 8;
        b = (b * (8 - fog) + 24 * fog) / 8;
    }
    return rgb15(clamp_int(r, 0, 31), clamp_int(g, 0, 31), clamp_int(b, 0, 31));
}

/* 3D DDA fixed-point: Q8 untuk posisi/jarak dan Q14 untuk arah ray. */
static uint16_t cast_ray_q8(int32_t camXQ8, int32_t camYQ8, int32_t camZQ8,
                            int32_t dirXQ14, int32_t dirYQ14, int32_t dirZQ14,
                            int32_t deltaXQ8, int32_t deltaYQ8,
                            int32_t deltaZQ8, int screenX, int screenY) {
    int mapX = camXQ8 >> 8;
    int mapY = camYQ8 >> 8;
    int mapZ = camZQ8 >> 8;
    int stepX = dirXQ14 < 0 ? -1 : 1;
    int stepY = dirYQ14 < 0 ? -1 : 1;
    int stepZ = dirZQ14 < 0 ? -1 : 1;
    int32_t distToX = stepX > 0 ? ((mapX + 1) * 256 - camXQ8) : (camXQ8 - mapX * 256);
    int32_t distToY = stepY > 0 ? ((mapY + 1) * 256 - camYQ8) : (camYQ8 - mapY * 256);
    int32_t distToZ = stepZ > 0 ? ((mapZ + 1) * 256 - camZQ8) : (camZQ8 - mapZ * 256);
    int32_t maxX = (deltaXQ8 * distToX) >> 8;
    int32_t maxY = (deltaYQ8 * distToY) >> 8;
    int32_t maxZ = (deltaZQ8 * distToZ) >> 8;
    int32_t distanceQ8 = 0;
    int side = 2;
    int stepDirection = -1;
    int i;

    for (i = 0; i < MAX_RAY_STEPS; ++i) {
        int block = block_at(mapX, mapY, mapZ);
        if (block != BLOCK_AIR) {
            int32_t hitXQ8 = camXQ8 + ((dirXQ14 * distanceQ8) >> 14);
            int32_t hitYQ8 = camYQ8 + ((dirYQ14 * distanceQ8) >> 14);
            int32_t hitZQ8 = camZQ8 + ((dirZQ14 * distanceQ8) >> 14);
            return block_color(block, side, stepDirection,
                               hitXQ8, hitYQ8, hitZQ8, distanceQ8);
        }

        if (maxX < maxY && maxX < maxZ) {
            distanceQ8 = maxX; maxX += deltaXQ8; mapX += stepX;
            side = 0; stepDirection = stepX;
        } else if (maxY < maxZ) {
            distanceQ8 = maxY; maxY += deltaYQ8; mapY += stepY;
            side = 2; stepDirection = stepY;
        } else {
            distanceQ8 = maxZ; maxZ += deltaZQ8; mapZ += stepZ;
            side = 1; stepDirection = stepZ;
        }
        if (distanceQ8 > MAX_DISTANCE_Q8) break;
    }
    return sky_color(screenX, screenY);
}

static void render_world(void) {
    int32_t camXQ8 = (int32_t)(playerX * 256.0f);
    int32_t camZQ8 = (int32_t)(playerZ * 256.0f);
    int32_t camYQ8 = (ground_height_at((int)playerX, (int)playerZ) * 256) +
                     (int32_t)(1.55f * 256.0f) + (int32_t)(jumpHeight * 256.0f);
    int32_t sinYaw = (int32_t)sinQ14[cameraAngle];
    int32_t cosYaw = (int32_t)cosQ14[cameraAngle];
    int x, y;

    /* Arah ray horizontal dan reciprocal disiapkan sekali per kolom. */
    for (x = 0; x < RENDER_W; ++x) {
        columnDirX[x] = sinYaw + ((cosYaw * (int32_t)screenRayXQ14[x]) >> 14);
        columnDirZ[x] = -cosYaw + ((sinYaw * (int32_t)screenRayXQ14[x]) >> 14);
        columnDeltaX[x] = reciprocal_delta_q8(columnDirX[x]);
        columnDeltaZ[x] = reciprocal_delta_q8(columnDirZ[x]);
    }

    for (y = 0; y < RENDER_H; ++y) {
        int32_t dirY = (int32_t)screenRayYQ14[y] + (int32_t)cameraPitchQ14;
        int32_t deltaY = reciprocal_delta_q8(dirY);
        rowDeltaY[y] = deltaY;
        for (x = 0; x < RENDER_W; ++x) {
            renderBuffer[y * RENDER_W + x] = cast_ray_q8(
                camXQ8, camYQ8, camZQ8,
                columnDirX[x], dirY, columnDirZ[x],
                columnDeltaX[x], deltaY, columnDeltaZ[x], x, y);
        }
    }

    currentTarget = trace_center_target();
    draw_hud();

    /* 60x40 diperbesar 4x nearest-neighbour ke 240x160. */
    for (y = 0; y < RENDER_H; ++y) {
        int outY;
        const uint16_t *src = &renderBuffer[y * RENDER_W];
        for (outY = 0; outY < 4; ++outY) {
            volatile uint16_t *dst = VRAM16 + ((y * 4 + outY) * SCREEN_W);
            for (x = 0; x < RENDER_W; ++x) {
                uint16_t color = src[x];
                int outX = x * 4;
                dst[outX] = color; dst[outX + 1] = color;
                dst[outX + 2] = color; dst[outX + 3] = color;
            }
        }
    }
}

static void update_game(void) {
    u16 held;
    u16 pressed;
    float speed;
    float forward = 0.0f;
    float side = 0.0f;
    float sinYaw, cosYaw;
    float nextX, nextZ;
    bool pitchControl;
    bool mineCombo;
    bool placeCombo;

    scanKeys();
    held = keysHeld();
    pressed = keysDown();

    if (held & KEY_LEFT) cameraAngle = (uint8_t)(cameraAngle - 2);
    if (held & KEY_RIGHT) cameraAngle = (uint8_t)(cameraAngle + 2);

    /* Tahan L + D-Pad atas/bawah untuk melihat naik/turun.
       L tanpa D-Pad vertikal tetap menjadi strafing kiri. */
    pitchControl = ((held & KEY_L) != 0) && ((held & (KEY_UP | KEY_DOWN)) != 0);
    if (pitchControl) {
        if (held & KEY_UP) cameraPitchQ14 += 160;
        if (held & KEY_DOWN) cameraPitchQ14 -= 160;
        cameraPitchQ14 = (int16_t)clamp_int(cameraPitchQ14, -7000, 7000);
    }

    speed = (held & KEY_B) ? 0.095f : 0.062f;
    if ((held & KEY_UP) && !pitchControl) forward += speed;
    if ((held & KEY_DOWN) && !pitchControl) forward -= speed;
    if ((held & KEY_L) && !pitchControl && !(held & KEY_SELECT)) side -= speed;
    if ((held & KEY_R) && !(held & KEY_SELECT)) side += speed;

    sinYaw = sinTable[cameraAngle];
    cosYaw = cosTable[cameraAngle];
    nextX = playerX + sinYaw * forward + cosYaw * side;
    nextZ = playerZ - cosYaw * forward + sinYaw * side;
    if (can_move_to(nextX, playerZ)) playerX = nextX;
    if (can_move_to(playerX, nextZ)) playerZ = nextZ;

    /* SELECT sendiri memilih material berikutnya. */
    if ((pressed & KEY_SELECT) && !(held & (KEY_L | KEY_R)))
        selectedBlockSlot = (uint8_t)((selectedBlockSlot + 1) % 5);

    /* Kombinasi SELECT+L menambang, SELECT+R memasang.
       L/R tidak melakukan strafing selama SELECT ditahan. */
    mineCombo = !pitchControl &&
                ((held & (KEY_SELECT | KEY_L)) == (KEY_SELECT | KEY_L)) &&
                ((held & KEY_R) == 0);
    placeCombo = !pitchControl &&
                 ((held & (KEY_SELECT | KEY_R)) == (KEY_SELECT | KEY_R)) &&
                 ((held & KEY_L) == 0);

    if (!mineCombo) mineLatch = false;
    if (!placeCombo) placeLatch = false;
    if (mineCombo && !mineLatch) {
        mine_target_block();
        mineLatch = true;
    }
    if (placeCombo && !placeLatch) {
        place_selected_block();
        placeLatch = true;
    }

    if ((pressed & KEY_A) && onGround) {
        jumpVelocity = 0.20f;
        onGround = false;
    }
    if (!onGround) {
        jumpHeight += jumpVelocity;
        jumpVelocity -= 0.016f;
        if (jumpHeight <= 0.0f) {
            jumpHeight = 0.0f;
            jumpVelocity = 0.0f;
            onGround = true;
        }
    }

    if (pressed & KEY_START) {
        playerX = 16.5f;
        playerZ = 26.5f;
        cameraAngle = 0;
        cameraPitchQ14 = 0;
        jumpHeight = 0.0f;
        jumpVelocity = 0.0f;
        onGround = true;
        mineLatch = false;
        placeLatch = false;
    }

    currentTarget = trace_center_target();
}

int main(void) {
    irqInit();
    irqEnable(IRQ_VBLANK);
    SetMode(MODE_3 | BG2_ENABLE);
    init_tables();
    generate_world();

    while (1) {
        VBlankIntrWait();
        update_game();
        render_world();
    }
    return 0;
}
