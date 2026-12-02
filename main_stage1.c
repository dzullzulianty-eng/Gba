/*
 * MiniCraft 3D GBA - Stage 1 (revisi)
 * Prototipe sandbox 3D bergaya blok untuk Game Boy Advance.
 * Renderer terrain memakai ray-marching kolom pada 120x80 lalu di-upscale
 * nearest-neighbour ke layar GBA 240x160.
 */
#include <gba.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#define SCREEN_W       240
#define SCREEN_H       160
#define RENDER_W       120
#define RENDER_H       80
#define WORLD_W        48
#define WORLD_H        48
#define ANGLE_COUNT    256
#define PI_F           3.14159265358979323846f
#define DEG_TO_RAD     (PI_F / 180.0f)
#define VRAM16         ((volatile uint16_t *)0x06000000)

/* Semua buffer berada di RAM kerja GBA (EWRAM), bukan di stack. */
static uint16_t renderBuffer[RENDER_W * RENDER_H];
static uint8_t world[WORLD_H][WORLD_W];
static float sinTable[ANGLE_COUNT];
static float cosTable[ANGLE_COUNT];
static int8_t rayOffset[RENDER_W];

static float playerX = 24.0f;
static float playerZ = 35.0f;
static float jumpHeight = 0.0f;
static float jumpVelocity = 0.0f;
static uint8_t cameraAngle = 0;
static bool onGround = true;

static inline uint16_t rgb15(int r, int g, int b) {
    return (uint16_t)((r & 31) | ((g & 31) << 5) | ((b & 31) << 10));
}

static inline int clamp_int(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static void init_tables(void) {
    int i;
    for (i = 0; i < ANGLE_COUNT; ++i) {
        float a = ((float)i * (2.0f * PI_F)) / (float)ANGLE_COUNT;
        sinTable[i] = sinf(a);
        cosTable[i] = cosf(a);
    }

    /* Bidang pandang kira-kira 70 derajat. */
    for (i = 0; i < RENDER_W; ++i) {
        int centered = i - (RENDER_W / 2);
        rayOffset[i] = (int8_t)((centered * 50) / RENDER_W);
    }
}

static void generate_world(void) {
    int x, z;
    for (z = 0; z < WORLD_H; ++z) {
        for (x = 0; x < WORLD_W; ++x) {
            int noise = (x * 17 + z * 13 + ((x * z) >> 2)) % 19;
            int ridge = ((x / 7 + z / 9) % 4);
            int height = 2 + (noise / 5) + ((ridge == 0) ? 1 : 0);

            /* Dua dataran tinggi agar bentuk horizon terlihat jelas. */
            if (x >= 9 && x <= 15 && z >= 11 && z <= 17) height = 5;
            if (x >= 30 && x <= 37 && z >= 22 && z <= 29) height = 5;

            /* Batas dunia dibuat rendah agar pemain tidak keluar map. */
            if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_H - 2) {
                height = 1;
            }
            world[z][x] = (uint8_t)clamp_int(height, 1, 5);
        }
    }
}

static int terrain_height(int x, int z) {
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_H) return 1;
    return (int)world[z][x];
}

static int player_ground_height(float x, float z) {
    return terrain_height((int)x, (int)z);
}

static bool inside_world(float x, float z) {
    return (x >= 2.2f && z >= 2.2f &&
            x < (float)WORLD_W - 2.2f &&
            z < (float)WORLD_H - 2.2f);
}

static uint16_t terrain_color(int x, int z, int height, int face, int distanceStep) {
    int noise = (x * 7 + z * 11 + (x * z)) & 3;
    int r, g, b;

    if (height >= 5) {
        /* Batu di permukaan dataran paling tinggi. */
        r = 12 + noise;
        g = 13 + noise;
        b = 15 + noise;
    } else if (face == 1) {
        /* Sisi blok yang membelakangi cahaya. */
        r = 4 + noise;
        g = 11 + noise;
        b = 4;
    } else {
        /* Rumput. */
        r = 5 + noise;
        g = 17 + noise;
        b = 5 + (noise / 2);
    }

    if (distanceStep > 55) {
        /* Kabut sederhana untuk memisahkan objek jauh. */
        int fog = clamp_int((distanceStep - 55) / 5, 0, 7);
        r = (r * (8 - fog) + 8 * fog) / 8;
        g = (g * (8 - fog) + 15 * fog) / 8;
        b = (b * (8 - fog) + 24 * fog) / 8;
    }
    return rgb15(r, g, b);
}

static void draw_background(int horizon) {
    int x, y;
    for (y = 0; y < RENDER_H; ++y) {
        uint16_t color;
        if (y < horizon) {
            int blue = clamp_int(19 + (horizon - y) / 5, 19, 31);
            color = rgb15(8, 16, blue);
        } else {
            int shade = clamp_int((y - horizon) / 12, 0, 5);
            color = rgb15(3 + shade, 11 + shade, 4 + shade);
        }
        for (x = 0; x < RENDER_W; ++x) {
            renderBuffer[y * RENDER_W + x] = color;
        }
    }

    /* Awan kotak sederhana pada langit. */
    for (x = 17; x < 34; ++x) {
        renderBuffer[10 * RENDER_W + x] = rgb15(22, 25, 29);
        renderBuffer[11 * RENDER_W + x] = rgb15(22, 25, 29);
    }
    for (x = 76; x < 91; ++x) {
        renderBuffer[17 * RENDER_W + x] = rgb15(22, 25, 29);
    }
}

static void render_world(void) {
    const float focalLength = 43.0f;
    const float maxDistance = 28.0f;
    const float stepDistance = 0.28f;
    int horizon = 38;
    int screenX;
    float cameraHeight = (float)player_ground_height(playerX, playerZ) + 1.65f + jumpHeight;

    /* Saat melompat, horizon turun sedikit untuk memberi rasa kamera naik. */
    horizon = clamp_int(38 + (int)(jumpHeight * 5.0f), 30, 44);
    draw_background(horizon);

    for (screenX = 0; screenX < RENDER_W; ++screenX) {
        int angleIndex = ((int)cameraAngle + (int)rayOffset[screenX]) & 255;
        float dirX = sinTable[angleIndex];
        float dirZ = -cosTable[angleIndex];
        int clipY = RENDER_H - 1;
        int previousHeight = -1;
        float distance;

        /* Ray bergerak dari dekat ke jauh dan menggambar siluet terrain. */
        for (distance = 0.65f; distance < maxDistance && clipY >= 0;
             distance += stepDistance) {
            int mapX = (int)(playerX + dirX * distance);
            int mapZ = (int)(playerZ + dirZ * distance);
            int height = terrain_height(mapX, mapZ);
            float projected = (float)horizon -
                (((float)height - cameraHeight) * focalLength / distance);
            int topY = (int)projected;

            if (topY < 0) topY = 0;
            if (topY > RENDER_H) topY = RENDER_H;

            if (topY < clipY) {
                int face = (previousHeight >= 0 && height < previousHeight) ? 1 : 0;
                uint16_t color = terrain_color(mapX, mapZ, height, face,
                                               (int)(distance * 4.0f));
                int y;
                for (y = topY; y <= clipY; ++y) {
                    renderBuffer[y * RENDER_W + screenX] = color;
                }
                clipY = topY;
            }
            previousHeight = height;
        }
    }

    /* Bidik silang kecil di tengah layar. */
    renderBuffer[39 * RENDER_W + 59] = rgb15(31, 31, 31);
    renderBuffer[39 * RENDER_W + 61] = rgb15(31, 31, 31);
    renderBuffer[38 * RENDER_W + 60] = rgb15(31, 31, 31);
    renderBuffer[40 * RENDER_W + 60] = rgb15(31, 31, 31);

    /* Upscale 2x nearest-neighbour: pixel terlihat lebih besar dan tajam. */
    {
        int y, x;
        for (y = 0; y < RENDER_H; ++y) {
            volatile uint16_t *row0 = VRAM16 + (y * 2) * SCREEN_W;
            volatile uint16_t *row1 = row0 + SCREEN_W;
            const uint16_t *src = &renderBuffer[y * RENDER_W];
            for (x = 0; x < RENDER_W; ++x) {
                uint16_t c = src[x];
                int outX = x * 2;
                row0[outX] = c;
                row0[outX + 1] = c;
                row1[outX] = c;
                row1[outX + 1] = c;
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

    scanKeys();
    held = keysHeld();
    pressed = keysDown();

    if (held & KEY_LEFT)  cameraAngle = (uint8_t)(cameraAngle - 2);
    if (held & KEY_RIGHT) cameraAngle = (uint8_t)(cameraAngle + 2);

    speed = (held & KEY_B) ? 0.105f : 0.070f;
    if (held & KEY_UP)   forward += speed;
    if (held & KEY_DOWN) forward -= speed;
    if (held & KEY_L)    side -= speed;
    if (held & KEY_R)    side += speed;

    sinYaw = sinTable[cameraAngle];
    cosYaw = cosTable[cameraAngle];
    nextX = playerX + sinYaw * forward + cosYaw * side;
    nextZ = playerZ - cosYaw * forward + sinYaw * side;

    /* Batasi pemain di area contoh agar tidak keluar dari peta. */
    if (inside_world(nextX, playerZ)) playerX = nextX;
    if (inside_world(playerX, nextZ)) playerZ = nextZ;

    if ((pressed & KEY_A) && onGround) {
        jumpVelocity = 0.22f;
        onGround = false;
    }

    if (!onGround) {
        jumpHeight += jumpVelocity;
        jumpVelocity -= 0.018f;
        if (jumpHeight <= 0.0f) {
            jumpHeight = 0.0f;
            jumpVelocity = 0.0f;
            onGround = true;
        }
    }

    if (pressed & KEY_START) {
        playerX = 24.0f;
        playerZ = 35.0f;
        cameraAngle = 0;
        jumpHeight = 0.0f;
        jumpVelocity = 0.0f;
        onGround = true;
    }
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
