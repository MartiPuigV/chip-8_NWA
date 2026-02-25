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

/*
typedef enum {
    CHIP8  = 0,
    SCHIP  = 1,
} Variant;
*/

static const u16 SMALL_FONT_ADDR  = 0x00;
// static const u16 BIG_FONT_ADDR    = 0x50;
// The digits can be stored anywhere in the interpreters
// allocated space, [0 - 511]
static const u16 RAM_PROGRAM_BASE   = 0x200; // 512
// static const u16 RAM_PROGRAM_ETI660 = 0x600; // 1536
// static const u16 RAM_END            = 0xFFF; // 4095

static const u8 SCALE = 5; // Changes based on variant
static const eadk_color_t FORE = 0xFFFF;
static const eadk_color_t BACK = 0x0000;
static const eadk_color_t DIFF = FORE - BACK;
static const eadk_rect_t  EMU_RECT = { 0, 40, 320, 160 };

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

/*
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
*/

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

// ----- Globals -----

// static Variant variant = CHIP8;

static const u8  REG_HZ = 60; // Maybe ?
static const u64 CPU_HZ = REG_HZ * 15; // Make it change with variant

static u8 ram[4096] = {0};
static u8 rom[4096] = {0};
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

// Screen is 64px wide and 32px high
// To be implemented: variable screen resolutions
static u8 screen[32 * 64] = {0};
static u8 disp_wait       =  0;

// static u8 extended_mode = 0;

// -~-~- Debug -~-~-

typedef enum {
    DEBUG = 1,
    PAUSE = 2,
    ABORT = 4,
    RESET = 8,
} DebugSignal;

static u8 debug_mask = 0;

u8 debug_has(DebugSignal sig) { return debug_mask & sig; }
void debug_add(DebugSignal sig) { debug_mask |= sig; }
void debug_sub(DebugSignal sig) { debug_mask &= ~sig; }
void debug_flip_sig(DebugSignal sig) { debug_mask ^= sig; }

static u64 _dbg_kb = 0;
static u64  dbg_kb = 0;

// ----- Init. -----

void load_small_font() {
    memcpy(ram + SMALL_FONT_ADDR, SMALL_FONT, 0x50);
}

void load_big_font() {
    // memcpy(ram + BIG_FONT_ADDR, BIG_FONT, 100);
    ;
}

void load_rom() {
    // if (!(rom[0]<<8) | rom[1])) memcpy(rom, NOROM, 54 * sizeof(u8));
    memcpy(ram + RAM_PROGRAM_BASE, rom, 3584 * sizeof(u8));
}

void reset_stack() {
    memset(stack, 0, 16 * sizeof(u16));
}

void reset_vregs() {
    memset(V, 0, 16 * sizeof(u8));
}

void reset_debug_mask() {
    debug_mask = RESET;
    // debug_mask &= 1; // Only keep debug, if it already was there
}

void reset_seq() {
    memset(screen, 0, 32 * 64 * sizeof(u8));
    memset(ram, 0, 4096 * sizeof(u8));
    load_small_font();

    PC = RAM_PROGRAM_BASE;
    SP = 0x000;
    II = 0x000;
    DT = 0x000;
    ST = 0x000;
    reset_vregs();
    reset_stack();
    reset_debug_mask();

    eadk_display_push_rect_uniform(EMU_RECT, 0x00);
    load_rom();
}

// ----- Memory wrapper -----

u8 ram_read(u16 addr) {
    return ram[ addr & 0xFFF ];
}

void ram_write(u16 addr, u8 value) {
    ram[ addr & 0xFFF ] = value;
}

// ----- Display -----

void write_sprite(u8* sprite, u8 n, u8 x, u8 y) {
    // n: sprite array size. Returns if any pixel was erased
    V[15] = 0;

    y %= 32;
    x %= 64;

    for (u8 iy = 0; iy < n; ++iy) {
        u8 row = sprite[iy];
        u8 ypos = (y + iy);
        if (ypos > 31) return;

        for (u8 ix = 0; ix < 8; ++ix) {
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
    for (u16 i = 0; i < (32 * 64); ++i) {
        eadk_display_push_rect_uniform((eadk_rect_t){
            SCALE * (i & 0x3F),
            SCALE * (i >> 0x6) + 40,
            SCALE, SCALE
        }, DIFF * screen[i] + BACK);
    }
} // Thanks Janitor Raus

// ----- Keyboard -----

void fetch_kb() {
    u64 keyboard = eadk_keyboard_scan();

    for (u8 i = 0; i < 16; ++i) {
        _kb[i] = kb[i];
        kb[i] = eadk_keyboard_key_down(keyboard, keys[i]);
    }
}

void fetch_dbg_kb() {
    _dbg_kb = dbg_kb;
    dbg_kb = eadk_keyboard_scan();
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

    for (u8 i = 0; i < 4; ++i) {
        unsigned char digit = digits[i];
        digits[i] = (digit > 9) ? 'A' + (digit - 10) : '0' + digit;
    }

    return digits;
}

void debug_instr(u16 instr) {
    unsigned char* ihex = u16tos(instr);
    eadk_display_draw_string((const char*)ihex, (eadk_point_t){ 40, 0 }, 1, eadk_color_red, eadk_color_black);
    free(ihex);
}

void debug_pc() {
    unsigned char* ihex = u16tos(PC);
    eadk_display_draw_string((const char*)ihex, (eadk_point_t){ 40, 20 }, 1, eadk_color_red, eadk_color_black);
    free(ihex);
}

u8 dbg_just_released(eadk_key_t key) {
    return eadk_keyboard_key_down(_dbg_kb, key) && !eadk_keyboard_key_down(dbg_kb, key);
}

void clear_center() {
    eadk_display_push_rect_uniform((eadk_rect_t){ 0, 110, 320, 20 }, 0x00);
}

void clear_debug_panel() {
    eadk_display_push_rect_uniform((eadk_rect_t){ 0, 0, 320, 40 }, 0x00);
}

void draw_string_centered(const char* text, eadk_color_t fore, eadk_color_t back) {
    clear_center();
    eadk_display_draw_string(
        text,
        (eadk_point_t) { 160 - 10*(strlen(text)/2), 110 },
        true, fore, back
    );
}

void display_debug_panel(u16 instr) {
    clear_debug_panel();
    eadk_display_draw_string("OP: ", (eadk_point_t){0}, true, eadk_color_red, 0x00);
    eadk_display_draw_string("PC: ", (eadk_point_t){ 0, 20 }, true, eadk_color_red, 0x00);

    debug_instr(instr);
    debug_pc();

    if (debug_has(PAUSE)) {
        eadk_display_draw_string("PAUSED", (eadk_point_t){ 100, 0 }, true, eadk_color_red, 0x00);
    }
}

void menu_select_rom() {
    eadk_display_push_rect_uniform(EMU_RECT, 0x00);
    const char* rom_names[0xFF] = {0};
    const int records = extapp_fileListWithExtension(rom_names, 0xFF, "ch8");

    if (records < 1) { // -1 err or 0 no .ch8 files
        draw_string_centered("Couldn't find any ROMs", 0xFFFF, 0x00);
        eadk_timing_msleep(5000);
        return;
    }

    int idx = 0;
    draw_string_centered(rom_names[0], 0xFFFF, 0x00);

    while (1) {
        eadk_timing_msleep(50);
        fetch_dbg_kb();

        if (dbg_just_released(eadk_key_plus) || dbg_just_released(eadk_key_up)) ++idx;
        else if (dbg_just_released(eadk_key_minus) || dbg_just_released(eadk_key_down)) --idx;
        else if (dbg_just_released(eadk_key_ok) || dbg_just_released(eadk_key_exe)) break;
        else continue;

        idx = (idx + records) % records;
        draw_string_centered(rom_names[idx], 0xFFFF, 0x00);
    }

    size_t file_size = 0;
    const char* buffer = extapp_fileRead(rom_names[idx], &file_size);

    if (file_size > 3584) {
        draw_string_centered("ROM size over 3584 bytes", 0xFFFF, 0x00);
        eadk_timing_msleep(500);
        menu_select_rom(); // Don't like this @fixme
    } else {
        memset(rom, 0, 4096 * sizeof(u8));
        memcpy(rom, buffer, file_size);
        draw_string_centered("Loaded ROM!", 0xFFFF, 0x00);
        eadk_timing_msleep(500);
    }

    eadk_display_push_rect_uniform(eadk_screen_rect, 0x00);
}

void handle_binds() {
    if (dbg_just_released(eadk_key_minus)) {
        debug_flip_sig(PAUSE);
        if (debug_has(PAUSE)) debug_add(DEBUG);
        eadk_display_push_rect_uniform((eadk_rect_t){ 100, 0, 220, 40 }, 0x00);
    }

    if (dbg_just_released(eadk_key_ok)) {
        menu_select_rom();
        debug_add(RESET);
    }

    if (dbg_just_released(eadk_key_back)) debug_add(RESET);

    if (dbg_just_released(eadk_key_var)) {
        debug_flip_sig(DEBUG);
        clear_debug_panel();
        if (debug_has(DEBUG)) display_debug_panel(ram[PC] << 8 | ram[PC+1]);
    }
}

// ----- Instructions -----

// -~-~- CHIP-8 -~-~-

void CLS() { // 0x00E0
    memset(screen, 0, sizeof(u8) * 32 * 64);
    eadk_display_push_rect_uniform(EMU_RECT, BACK);
    // No need to run display screen
    disp_wait = 1;
}

void RET() { // 0x00EE
    if (!SP) debug_add(ABORT);
    else PC = stack[--SP];
}

void JP(u16 instr) { // 0x1nnn   Why not JMP ?
    PC = ADDR(instr);
}

void CALL(u16 instr) { // 0x2nnn
    if (SP == 0xF) {
        debug_add(ABORT);
        return;
    }

    stack[SP++] = PC;
    PC = ADDR(instr);
}

void SE_V_BY(u16 instr) { // 0x3xkk
    if ( V[ X(instr) ] == KK(instr) ) PC += 2;
    // If V[x] == kk, PC += 2. AKA skip next if V[x] == kk
}

void SNE_V_BY(u16 instr) { // 0x4xkk
    if ( V[ X(instr) ] != KK(instr) ) PC += 2;
}

void SE_V_VY(u16 instr) { // 0x5xy0
    if ( V[ Y(instr) ] == V[ X(instr) ] ) PC += 2;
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
    // V[15] *= (variant >= SCHIP); // @quirk
    V[ X(instr) ] |= V [ Y(instr) ];
    V[15] = 0;
    // V[x] = V[x] | V[y]
}

void AND(u16 instr) { // 0x8xy2
    // V[15] *= (variant >= SCHIP); // @quirk
    V[ X(instr) ] &= V [ Y(instr) ];
    V[15] = 0;
    // V[x] = V[x] & V[y]
}

void XOR(u16 instr) { // 0x8xy3
    // V[15] *= (variant >= SCHIP); // @quirk
    V[ X(instr) ] ^= V [ Y(instr) ];
    V[15] = 0;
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
    // u8 i = (variant < SCHIP) ? Y(instr) : X(instr);
    u8 y = Y(instr);
    u8 vf = V[y] & 1;
    V[ X(instr) ] = V[y] >> 1;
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
    // u8 i = (variant < SCHIP) ? Y(instr) : X(instr);
    u8 y = Y(instr);
    u8 vf = (V[y] >> 7) & 1;
    V[ X(instr) ] = V[y] << 1;
    V[15] = vf;
}

void SNE_V_VY(u16 instr) { // 0x9xy0
    if ( V[ X(instr) ] != V[ Y(instr) ] ) PC += 2;
    // Skip next if V != Vy
}

void LD_II(u16 instr) { // 0xAnnn
    II = ADDR(instr);
}

void JP_V0(u16 instr) { // 0xBnnn
    // @quirk
    // u8 i = (variant >= SCHIP) * X(instr);
    PC = ADDR(instr) + V[0];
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
    disp_wait = 1;
}

void SKP(u16 instr) { // 0xEx9E
    u8 x = X(instr);
    if (kb[ V[x] & 0xF ]) PC += 2;
    // Skip if key with value V[x] is pressed
}

void SKNP(u16 instr) { // 0xExA1
    u8 x = X(instr);
    if (!kb[ V[x] & 0xF ]) PC += 2;
    // Skip if key with value V[x] is unpressed
}

void LD_V_DT(u16 instr) { // 0xFx07
    V[ X(instr) ] = DT;
    // Store DT into V[x]
}

void LD_K(u16 instr) { // 0xFx0A
    for (u8 i = 0; i < 16; ++i) {
        if (_kb[i] && !kb[i]) {
            disp_wait = 1;
            V[ X(instr) ] = i;
            return;
        }
    }

    PC -= 2;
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
    II = SMALL_FONT_ADDR + 5 * (V[ X(instr) ] & 0xF);
}

void LD_B(u16 instr) { // 0xFx33
    u8 vx = V[ X(instr) ];
    ram_write(II + 0, (vx / 100) % 10);
    ram_write(II + 1, (vx / 10 ) % 10);
    ram_write(II + 2, vx % 10);
}

void LD_II_V(u16 instr) { // 0xFx55
    u8 x = X(instr);
    for (u16 i = 0; i <= x; ++i) ram_write(II + i, V[i]);
    // if (variant == CHIP8)
    II += x + 1;
}

void LD_V_II(u16 instr) { // 0xFx65
    u8 x = X(instr);
    for (u16 i = 0; i <= x; ++i) V[i] = ram_read(II + i);
    // if (variant == CHIP8)
    II += x + 1;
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
    // extended_mode = 0;
    ;
}

void HIGH() { // 0x00FF
    // @fixme @quirk
    // extended_mode = 1;
    ;
}

void DRW0(u16 instr) { // 0xDxy0
    // @fixme @quirk
    ;
}

void LD_BF(u16 instr) { // 0xFx30
    // II = BIG_FONT_ADDR + 10 * X(instr);
    ;
}

void LD_R_VX(u16 instr) { // 0xFx75
    u8 x = X(instr);
    if (x > 7) return;
    // for (u8 i = 0; i <= x; ++i) storage[i] = V[i];
}

void LD_VX_R(u16 instr) { // 0xFx85
    u8 x = X(instr);
    if (x > 7) return;
    // for (u8 i = 0; i <= x; ++i) V[i] = storage[i];
}

// -~-~- ERR -~-~-

void ERR(u16 instr) {
    // Debug for invalid instructions
    // Should only occur if you write your own ROMs
    char msg[27] = "Invalid instruction 0x    \0";
    unsigned char* digits = u16tos(instr);
    memcpy(msg + 22, digits, sizeof(char) * 4);
    free(digits);

    debug_add(ABORT);

    eadk_display_draw_string(msg, (eadk_point_t){0}, 1, eadk_color_red, eadk_color_black);
}

// ----- Step -----

void step() {
    if (debug_has(ABORT)) return;

    u16 instr = (ram_read(PC) << 8) | ram_read(PC + 1);

    if (debug_has(PAUSE) && debug_has(DEBUG)) display_debug_panel(instr);

    while (debug_has(PAUSE)) {
        fetch_dbg_kb();
        handle_binds();
        if (dbg_just_released(eadk_key_exe)) break;
        if (debug_has(RESET)) return;
        eadk_timing_msleep(10);
    }

    PC += 2;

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
                    LD_K(instr);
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
}

// ----- Main -----

int main() {
    eadk_display_push_rect_uniform(eadk_screen_rect, 0x0000);
    eadk_timing_msleep(500);
    memcpy(rom, NOROM, 54 * sizeof(u8));

    while (1) {
        reset_seq();
        debug_sub(RESET);
        clear_debug_panel();

        while (1) {
            u64 begin = eadk_timing_millis();

            fetch_kb();
            fetch_dbg_kb();
            handle_binds();

            if (debug_has(RESET)) break;

            if (ST) ST--; // Play sound ...
            if (DT) DT--;

            if (debug_has(ABORT)) {
                eadk_display_draw_string("SIG_ABORT", (eadk_point_t){ 100, 20 }, true, eadk_color_red, 0x00);
                eadk_timing_msleep(1000);
                eadk_display_push_rect_uniform((eadk_rect_t){ 0, 0, 320, 40 }, 0x00);
                break;
            }

            // Execute IPF
            for (u16 i = 0; (i < CPU_HZ/REG_HZ) && !disp_wait; i++) step();

            if (debug_has(DEBUG)) display_debug_panel(ram[PC] << 8 | ram[PC+1]);

            disp_wait = 0;

            u64 epoch = eadk_timing_millis() - begin;
            u64 diff = (1000/REG_HZ) - epoch;
            if (diff <= 1000/REG_HZ) eadk_timing_msleep(diff); // No underflow
        };
    }

    return 0;
}

