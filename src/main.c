#include "storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <eadk.h>

const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "CHIP-8";
const uint32_t eadk_api_level  __attribute__((section(".rodata.eadk_api_level"))) = 0;

// ----- Macros -----

#define ADDR(instr) ((instr) & 0xFFF)
#define N(instr)    ((instr) & 0xF)
#define X(instr)    (((instr) >> 8) & 0xF)
#define Y(instr)    (((instr) >> 4) & 0xF)
#define KK(instr)   ((instr) & 0xFF)

// ----- Types and Constants -----

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint64_t u64;

typedef enum {
    CHIP8  = 0,
    CHIP8x = 1,
    CHIP48 = 2,
    SCHIP  = 3,
    MCHIP8 = 4,
    XOCHIP = 5,
} Variant;

static const u16 SMALL_FONT_ADDR  = 0x00;
static const u16 BIG_FONT_ADDR    = 0x50;
// The digits can be stored anywhere in the interpreters
// allocated space, [0 - 511]
static const u16 RAM_PROGRAM_BASE   = 0x200; // 512
static const u16 RAM_PROGRAM_ETI660 = 0x600; // 1536
static const u16 RAM_END            = 0xFFF; // 4095

static const u8 SCALE = 5;
static const eadk_color_t FORE = 0xFFFF;
static const eadk_color_t BACK = 0x0000;
static const eadk_color_t DIFF = FORE - BACK;

static const u8 SMALL_FONT[0x50] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0,
    0x20, 0x60, 0x20, 0x20, 0x70,
    0xF0, 0x10, 0xF0, 0x80, 0xF0,
    0xF0, 0x10, 0xF0, 0x10, 0xF0,
    0x90, 0x90, 0xF0, 0x10, 0x10,
    0xF0, 0x80, 0xF0, 0x10, 0xF0,
    0xF0, 0x80, 0xF0, 0x90, 0xF0,
    0xF0, 0x10, 0x20, 0x40, 0x40,
    0xF0, 0x90, 0xF0, 0x90, 0xF0,
    0xF0, 0x90, 0xF0, 0x10, 0xF0,
    0xF0, 0x90, 0xF0, 0x90, 0x90,
    0xE0, 0x90, 0xE0, 0x90, 0xE0,
    0xF0, 0x80, 0x80, 0x80, 0xF0,
    0xE0, 0x90, 0x90, 0x90, 0xE0,
    0xF0, 0x80, 0xF0, 0x80, 0xF0,
    0xF0, 0x80, 0xF0, 0x80, 0x80,
};

static const u8 BIG_FONT[100] = {
    0x3C, 0x7E, 0xE7, 0xC3, 0xC3, 0xC3, 0xC3, 0xE7, 0x7E, 0x3C, // big 0
    0x18, 0x38, 0x58, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, // big 1
    0x3E, 0x7F, 0xC3, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xFF, 0xFF, // big 2
    0x3C, 0x7E, 0xC3, 0x03, 0x0E, 0x0E, 0x03, 0xC3, 0x7E, 0x3C, // big 3
    0x06, 0x0E, 0x1E, 0x36, 0x66, 0xC6, 0xFF, 0xFF, 0x06, 0x06, // big 4
    0xFF, 0xFF, 0xC0, 0xC0, 0xFC, 0xFE, 0x03, 0xC3, 0x7E, 0x3C, // big 5
    0x3E, 0x7C, 0xE0, 0xC0, 0xFC, 0xFE, 0xC3, 0xC3, 0x7E, 0x3C, // big 6
    0xFF, 0xFF, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x60, 0x60, // big 7
    0x3C, 0x7E, 0xC3, 0xC3, 0x7E, 0x7E, 0xC3, 0xC3, 0x7E, 0x3C, // big 8
    0x3C, 0x7E, 0xC3, 0xC3, 0x7F, 0x3F, 0x03, 0x03, 0x3E, 0x7C  // big 9
    // Thanks Gulrak
};

// Handmade ROM to display "N0 R0M"
static const u8 NOROM[54] = {
    0x60, 0x00, 0x61, 0x06, 0x62, 0x0c, 0x63, 0x12, 0x64,
    0x18, 0x65, 0x1e, 0xa2, 0x26, 0xd0, 0x05, 0xa0, 0x00,
    0xd1, 0x05, 0xa0, 0x8a, 0xd2, 0x05, 0xa2, 0x2b, 0xd3,
    0x05, 0xa0, 0x00, 0xd4, 0x05, 0xa2, 0x30, 0xd5, 0x05,
    0xb2, 0x24, 0x88, 0xc8, 0xa8, 0x98, 0x88, 0xf0, 0x88,
    0xf0, 0x88, 0x88, 0xf8, 0xa8, 0xa8, 0x88, 0x88, 0x00
};

static const eadk_key_t keys[16] = {
    eadk_key_dot,
    eadk_key_seven,
    eadk_key_eight,
    eadk_key_nine,
    eadk_key_four,
    eadk_key_five,
    eadk_key_six,
    eadk_key_one,
    eadk_key_two,
    eadk_key_three,
    eadk_key_zero,
    eadk_key_ee,
    eadk_key_left_parenthesis,
    eadk_key_multiplication,
    eadk_key_plus,
    eadk_key_ans,
};

static const u64 CPU_HZ = 60 * 12;
static const u8  REG_HZ = 60;

// Run instructions at 720Hz and update DT & ST at 60Hz
// Update screen if instruction does so.

// ----- Globals -----

static Variant variant = CHIP8;

static u8 ram[4096] = {0};
static u8 rom[256]  = {0};
static u8 V[16]     = {0};
// Special registers
static u16 PC = RAM_PROGRAM_BASE;
static u16 II = 0x0; // Really I, but it looks ugly in editor
static u8  SP = 0x0;
static u8  DT = 0x0;
static u8  ST = 0x0;

static u16 stack[16] = {0};
static u8  kb[16]    = {0};
static u8 _kb[16]    = {0}; // Previous kb buffer
static u8  await_key =  0;

// Screen is 64px wide and 32px high
// To be implemented: variable screen resolutions
static u8 screen[32 * 64] = {0};
static u8 draw_flag       =  0;

static u8 extended_mode = 0;

// ----- Init. -----

void load_small_font() {
    memcpy(ram + SMALL_FONT_ADDR, SMALL_FONT, 50);
}

void load_big_font() {
    memcpy(ram + BIG_FONT_ADDR, BIG_FONT, 100);
}

void load_rom() {
    memcpy(ram + RAM_PROGRAM_BASE, eadk_external_data, eadk_external_data_size * sizeof(char));
}

// ----- Display -----

void write_sprite(u8* sprite, u8 n, u8 x, u8 y) {
    // n: sprite array size. Returns if any pixel was erased
    V[15] = 0;

    y %= 32;
    x %= 64;

    for (u8 iy = 0; iy < n; iy++) {
        u8 row = sprite[iy];
        u8 ypos = (y + iy);
        if (ypos > 31) return;

        for (u8 ix = 0; ix < 8; ix++) {
            u8 xpos = (x + ix);
            if (xpos > 63) break;

            u8 bit = (row >> (7 - ix)) & 1;
            u16 idx = ypos * 64 + xpos;

            V[15] |= screen[idx] & bit;
            screen[idx] ^= bit;
        }
    }
}

void display_screen() {
    u16 i = 0;
    for (u8 y = 0; y < 32; y++) {
        for (u8 x = 0; x < 64; x++, i++) {
            eadk_display_push_rect_uniform((eadk_rect_t){ SCALE*x, 40 + SCALE*y, SCALE, SCALE }, DIFF * screen[i] + BACK);
        }
    }
}

// ----- Keyboard -----

void fetch_kb() {
    eadk_keyboard_state_t keyboard = eadk_keyboard_scan();
    for (u8 i = 0; i < 16; i++) {
        kb[i] = eadk_keyboard_key_down(keyboard, keys[i]);
    }
}

u8 kb_first_key() {
    for (u8 i = 0; i < 16; i++) {
        if (kb[i]) return i;
    }
    return 16; // 16 is no key
}

u8 kb_first_released() {
    for (u8 i = 0; i < 16; i++) {
        // Trust me it works. You can even do (_kb[i] ^ kb[i]) * _kb[i]
        if (_kb[i] == kb[i] + 1) return i;
    }
    return 16;
}

// ----- Debug -----

unsigned char* u16tos(u16 instr) {
    // Unsigned 16 bits to string of hex
    unsigned char* digits = malloc(5 * sizeof(unsigned char));

    digits[0] = (instr >> 12) & 0xF;
    digits[1] = X(instr);
    digits[2] = Y(instr);
    digits[3] = N(instr);
    digits[4] = '\0';

    for (u8 i = 0; i < 4; i++) {
        unsigned char digit = digits[i];
        digits[i] = (digit > 9) ? 'A' + (digit - 10) : '0' + digit;
    }

    return digits;
}

// ----- Instructions -----

// -~-~- CHIP-8 -~-~-

void CLS() { // 0x00E0
    memset(screen, 0, sizeof(u8) * 32 * 64);
    eadk_display_push_rect_uniform((eadk_rect_t){ 0, 40, 320, 260 }, BACK);
    // No need to run display screen
    draw_flag = 1;
}

void RET() { // 0x00EE
    PC = stack[--SP];
}

void JP(u16 instr) { // 0x1nnn   Why not JMP ?
    PC = ADDR(instr) - 2;
}

void CALL(u16 instr) { // 0x2nnn
    stack[SP++] = PC;
    PC = ADDR(instr) - 2;
}

void SE_V_BY(u16 instr) { // 0x3xkk
    PC += 2 * ( V[ X(instr) ] == KK(instr) );
    // If V[x] == kk, PC += 2. AKA skip next if V[x] == kk
}

void SNE_V_BY(u16 instr) { // 0x4xkk
    PC += 2 * ( V[ X(instr) ] != KK(instr) );
}

void SE_V_VY(u16 instr) { // 0x5xy0
    PC += 2* ( V[ Y(instr) ] == V[ X(instr) ] );
    // Skip next instr if V[x] == V[y]
}

void LD_V_BY(u16 instr) { // 0x6xkk
    V[ X(instr) ] = KK(instr);
    // Set V[x] to kk
}

void ADD_V_BY(u16 instr) { // 0x7xkk
    V[ X(instr) ] += KK(instr);
    // V[x] += kk
}

void LD_V_VY(u16 instr) { // 0x8xy0
    V[ X(instr) ] = V [ Y(instr) ];
    // V[x] = V[y]
}

void OR(u16 instr) { // 0x8xy1
    V[15] *= (variant >= SCHIP); // @quirk
    V[ X(instr) ] |= V [ Y(instr) ];
    // V[x] = V[x] | V[y]
}

void AND(u16 instr) { // 0x8xy2
    V[15] *= (variant >= SCHIP); // @quirk
    V[ X(instr) ] &= V [ Y(instr) ];
    // V[x] = V[x] & V[y]
}

void XOR(u16 instr) { // 0x8xy3
    V[15] *= (variant >= SCHIP); // @quirk
    V[ X(instr) ] ^= V [ Y(instr) ];
    // V[x] = V[x] ^ V[y]
}

void ADD_V_VY(u16 instr) { // 0x8xy4
    u8 vy = V[ Y(instr) ];
    u8 x = X(instr);
    u16 sum = V[x] + vy;
    // Refactor this to be like below
    u8 vf = (sum > 0xFF);
    V[x] = (sum & 0xFF);
    V[15] = vf;
    // V[x] += V[y], VF = Carry
}

void SUB(u16 instr) { // 0x8xy5
    u8 vy = V[ Y(instr) ];
    u8 x = X(instr);

    u8 vf = (V[x] >= vy);
    V[x] -= vy;
    V[15] = vf;
    // V[x] -= V[y], V[15] = NOT borrow
}

void SHR(u16 instr) { // 0x8xy6 {, Vy} ???
    // @quirk
    u8 i = (variant < SCHIP) ? Y(instr) : X(instr);
    u8 vf = V[i] & 1;
    V[ X(instr) ] = V[i] >> 1;
    V[15] = vf;
}

void SUBN(u16 instr) { // 0x8xy7
    u8 vy = V[ Y(instr) ];
    u8 x = X(instr);

    u8 vf = (vy >= V[x]);
    V[x] = vy - V[x];
    V[15] = vf;
    // V[x] -= V[y], V[15] = NOT borrow
}

void SHL(u16 instr) { // 0x8xyE {, Vy} ???
    // @quirk
    u8 i = (variant < SCHIP) ? Y(instr) : X(instr);
    u8 vf = (V[i] >> 7) & 1;
    V[ X(instr) ] = V[i] << 1;
    V[15] = vf;
}

void SNE_V_VY(u16 instr) { // 0x9xy0
    PC += 2 * ( V[ X(instr) ] != V[ Y(instr) ] );
    // Skip next if V != Vy
}

void LD_II(u16 instr) { // 0xAnnn
    II = ADDR(instr);
}

void JP_V0(u16 instr) { // 0xBnnn
    // @quirk
    u8 i = (variant >= SCHIP) * X(instr);
    PC = ADDR(instr) + V[i] - 2;
}

void RND(u16 instr) { // 0xCxkk
    u8 rnd = eadk_random() & 0xFF;
    u8 x = X(instr);
    V[x] = rnd & KK(instr);
}

void DRW(u16 instr) { // 0xDxyn
    // @quirk
    u8 n = (N(instr));
    u8 sprite[n];
    memcpy(sprite, ram + II, n);

    u8 x = X(instr);
    u8 y = Y(instr);
    write_sprite(sprite, n, V[x], V[y]);
    display_screen();
    draw_flag = 1;
}

void SKP(u16 instr) { // 0xEx9E
    u8 x = X(instr);
    PC += 2 * kb[ V[x] ];
    // Skip if key with value V[x] is pressed
}

void SKNP(u16 instr) { // 0xExA1
    u8 x = X(instr);
    PC += 2 * !kb[ V[x] ];
    // Skip if key with value V[x] is unpressed
}

void LD_V_DT(u16 instr) { // 0xFx07
    V[ X(instr) ] = DT;
    // Store DT into V[x]
}

void LD_K(u16 instr, u8 key) { // 0xFx0A
    // Stop all execution until key K is pressed
    await_key = 0;
    V[ X(instr) ] = key;
}

void LD_DT_V(u16 instr) { // 0xFx15
    DT = V[ X(instr) ];
}

void LD_ST(u16 instr) { // 0xFx18
    ST = V[ X(instr) ];
}

void ADD_II(u16 instr) { // 0xFx1E
    // @quirk
    II += V[ X(instr) ];
}

void LD_F(u16 instr) { // 0xFx29
    II = SMALL_FONT_ADDR + 5 * V[ X(instr) ];
}

void LD_B(u16 instr) { // 0xFx33
    u8 vx = V[ X(instr) ];
    ram[II + 0] = (vx / 100) % 10;
    ram[II + 1] = (vx / 10)  % 10;
    ram[II + 2] = vx % 10;
}

void LD_II_V(u16 instr) { // 0xFx55
    u8 x = X(instr);
    for (u8 i = 0; i <= x; i++) {
        ram[i + II] = V[i];
    }
    if (variant == CHIP8) II += x + 1;
}

void LD_V_II(u16 instr) { // Fx65
    u8 x = X(instr);
    for (u8 i = 0; i <= x; i++) {
        V[i] = ram[i + II];
    }
    if (variant == CHIP8) II += x + 1;
}

// -~-~- SCHIP v1.1 -~-~-

void SCD(u16 instr) { // 0x00Cn
    // @fixme @quirk
    // scroll(screen, N(instr));
    ;
}

void SCR() { // 0x00FB
    // @fixme @quirk
    ;
}

void SCL() { // 0x00FC
    // @fixme @quirk
    ;
}

void EXIT() { // 0x00FD
    // @fixme
    ;
}

void LOW() { // 0x00FE
    // @fixme @quirk
    extended_mode = 0;
}

void HIGH() { // 0x00FF
    // @fixme @quirk
    extended_mode = 1;
}

void DRW0(u16 instr) { // 0xDxy0
    // @fixme @quirk
    ;
}

void LD_BF(u16 instr) { // 0xFx30
    II = BIG_FONT_ADDR + 10 * X(instr);
}

void LD_R_VX(u16 instr) { // 0xFx75
    u8 x = X(instr);
    if (x > 7) return;
    for (u8 i = 0; i < x; i++) {
        rom[i] = V[i];
    }
}

void LD_VX_R(u16 instr) { // 0xFx85
    u8 x = X(instr);
    if (x > 7) return;
    for (u8 i = 0; i < x; i++) {
        V[i] = rom[i];
    }
}

// -~-~- ERR -~-~-

void ERR(u16 instr) {
    // Debug for invalid instructions
    // Should only occur if you write your own ROMs
    char msg[27] = "Invalid instruction 0x    \0";
    unsigned char* digits = u16tos(instr);
    memcpy(msg + 22, digits, sizeof(char) * 4);
    free(digits);

    eadk_display_draw_string(msg, (eadk_point_t){0}, 1, eadk_color_red, eadk_color_black);
    eadk_timing_msleep(5000);
}

// ----- Step -----

void step() {
    memcpy(_kb, kb, sizeof(u8) * 16);
    fetch_kb();

    if (await_key == 1) {
        u8 key = kb_first_released();
        if (key < 16) await_key = 2;
        return;
    }

    u16 instr = (ram[PC] << 8) | (ram[PC + 1]);

    unsigned char* ihex = u16tos(instr);
    eadk_display_draw_string((const char*)ihex, (eadk_point_t){0}, 1, eadk_color_red, eadk_color_black);
    free(ihex);

    switch((instr >> 12) & 0xF) {
        case 0:
            if (instr == 0x00E0) CLS();
            else if (instr == 0x00EE) RET();
            else ERR(instr);
            break;
        case 1:
            JP(instr);
            break;
        case 2:
            CALL(instr);
            break;
        case 3:
            SE_V_BY(instr);
            break;
        case 4:
            SNE_V_BY(instr);
            break;
        case 5:
            if ( N(instr) != 0 ) ERR(instr);
            else SE_V_VY(instr);
            break;
        case 6:
            LD_V_BY(instr);
            break;
        case 7:
            ADD_V_BY(instr);
            break;
        case 8:
            switch( N(instr) ) {
                case 0:
                    LD_V_VY(instr);
                    break;
                case 1:
                    OR(instr);
                    break;
                case 2:
                    AND(instr);
                    break;
                case 3:
                    XOR(instr);
                    break;
                case 4:
                    ADD_V_VY(instr);
                    break;
                case 5:
                    SUB(instr);
                    break;
                case 6:
                    SHR(instr);
                    break;
                case 7:
                    SUBN(instr);
                    break;
                case 0xE:
                    SHL(instr);
                    break;
                default:
                    ERR(instr);
            }
            break;
        case 9:
            if ( !(N(instr)) ) SNE_V_VY(instr);
            else ERR(instr);
            break;
        case 0xA:
            LD_II(instr);
            break;
        case 0xB:
            JP_V0(instr);
            break;
        case 0xC:
            RND(instr);
            break;
        case 0xD:
            DRW(instr);
            break;
        case 0xE:
            if ( KK(instr) == 0x9E ) SKP(instr);
            else if ( KK(instr) == 0xA1 ) SKNP(instr);
            else ERR(instr);
            break;
        case 0xF:
            switch( KK(instr) ) {
                case 0x07:
                    LD_V_DT(instr);
                    break;
                case 0x0A:
                    // Kind of scuffed
                    if (!await_key) await_key = 1;
                    else if (await_key > 1) LD_K(instr, kb_first_key());
                    break;
                case 0x15:
                    LD_DT_V(instr);
                    break;
                case 0x18:
                    LD_ST(instr);
                    break;
                case 0x1E:
                    ADD_II(instr);
                    break;
                case 0x29:
                    LD_F(instr);
                    break;
                case 0x33:
                    LD_B(instr);
                    break;
                case 0x55:
                    LD_II_V(instr);
                    break;
                case 0x65:
                    LD_V_II(instr);
                    break;
                default:
                    ERR(instr);
            }
            break;
        default:
            ERR(instr);
    }

    PC += 2;
}

// ----- Main -----

int main() {
    eadk_display_push_rect_uniform(eadk_screen_rect, 0x0000);

    load_small_font();
    load_rom();

    while (1) {
        eadk_timing_msleep(1000/REG_HZ);

        for (u16 i = 0; (i < CPU_HZ/REG_HZ) && !draw_flag; i++) step();

        if (ST) ST--; // Play sound ...
        if (DT) DT--;

        draw_flag = 0;
    };

    return 0;
}

