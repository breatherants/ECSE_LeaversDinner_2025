#include <stdio.h>
#include "pico/stdlib.h"
#include <string.h>
#include "matrix_display.hpp"
#include "pindefs.hpp"
#include "pico_flash.hpp"
#include "clw_dbgutils.h"

#define STR_BUFFER_LEN 128

void init_gpio(void) {
    gpio_init_mask(MASK_ALL_COLS | MASK_ALL_ROWS);
    gpio_set_dir_masked(MASK_ALL_COLS | MASK_ALL_ROWS, MASK_ALL_COLS | MASK_ALL_ROWS);
    gpio_put_masked(MASK_ALL_ROWS, MASK_ALL_ROWS);
    gpio_set_drive_strength(LED_C1, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C2, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C3, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C4, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C5, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_dir(PB1, 0);
    gpio_set_dir(PB2, 0);
    gpio_pull_up(PB1);
    gpio_pull_up(PB2);
}

// -------------------------------------------------------------------
// 5x5 raw frames
// -------------------------------------------------------------------
const uint8_t heart_frame[5] = {
    0b01000,
    0b11100,
    0b01110,
    0b11100,
    0b01000
};

const uint8_t infinity_frame[5] = {
    0b00100,
    0b01010,
    0b00100,
    0b01010,
    0b00100
};

const uint8_t blank_frame[5] = {0, 0, 0, 0, 0};

// -------------------------------------------------------------------
// Display modes
// -------------------------------------------------------------------
enum disp_mode {
    IDLE_ANIMATION = 0,
    BIRTHDAY_SCROLL = 1,
    EASTER_EGG = 2
};

disp_mode display_mode = IDLE_ANIMATION;

// -------------------------------------------------------------------
// Strings
// -------------------------------------------------------------------
char birthdayString[STR_BUFFER_LEN] = " Happy Birthday Helena I love you";
char tempBuffer[STR_BUFFER_LEN] = {0};
uint8_t tempBufferIdx = 0;

// -------------------------------------------------------------------
// Scrolling
// -------------------------------------------------------------------
uint counter = 0;
uint scroll_count = 0;
const uint8_t * current_char;
repeating_timer_t scroll_timer = {0};

void scroll_screen(void) {
    scroll_chars();
    scroll_count++;
    if (scroll_count == 7) {
        counter = (counter + 1) % strlen(birthdayString);
        const uint8_t * c = char_to_matrix(birthdayString[counter]);
        add_char_to_scroll(c);
        scroll_count = 5 - ((c[0] & 0xE0) >> 5);
    }
}

bool scroll_timer_cb(repeating_timer_t * timer) {
    scroll_screen();
    return true;
}

void start_birthday_scroll(void) {
    counter = 0;
    const uint8_t * c = char_to_matrix(birthdayString[counter]);
    add_char_to_scroll_start(c);
    add_char_to_scroll(c);
    scroll_count = 5 - ((c[0] & 0xE0) >> 5);
    current_char = scroll_buff;
    add_repeating_timer_ms(-100, scroll_timer_cb, 0, &scroll_timer);
}

void stop_birthday_scroll(void) {
    cancel_repeating_timer(&scroll_timer);
}

// -------------------------------------------------------------------
// Non-blocking idle animation state machine
// -------------------------------------------------------------------
uint8_t anim_step = 0;
uint32_t anim_timer = 0;
const uint32_t HOLD_MS = 1500;
const uint32_t GAP_MS  = 200;

void tick_idle_animation(void) {
    uint32_t now = to_ms_since_boot(get_absolute_time());
    uint32_t elapsed = now - anim_timer;

    if (anim_step == 0) {
        disp_char(heart_frame);
        if (elapsed >= HOLD_MS) { anim_step = 1; anim_timer = now; }
    } else if (anim_step == 1) {
        disp_char(blank_frame);
        if (elapsed >= GAP_MS)  { anim_step = 2; anim_timer = now; }
    } else if (anim_step == 2) {
        disp_char(infinity_frame);
        if (elapsed >= HOLD_MS) { anim_step = 3; anim_timer = now; }
    } else if (anim_step == 3) {
        disp_char(blank_frame);
        if (elapsed >= GAP_MS)  { anim_step = 0; anim_timer = now; }
    }
}

// -------------------------------------------------------------------
// Blocking display for easter egg sequence
// -------------------------------------------------------------------
void display_raw_frame(const uint8_t * frame, uint32_t duration_ms) {
    uint32_t start = to_ms_since_boot(get_absolute_time());
    while (to_ms_since_boot(get_absolute_time()) - start < duration_ms) {
        disp_char(frame);
    }
}

void run_easter_egg(void) {
    display_raw_frame(char_to_matrix('H'), 800);
    display_raw_frame(blank_frame, 150);
    display_raw_frame(char_to_matrix('+'), 800);
    display_raw_frame(blank_frame, 150);
    display_raw_frame(char_to_matrix('A'), 800);
    display_raw_frame(blank_frame, 150);
    display_raw_frame(char_to_matrix('='), 800);
    display_raw_frame(blank_frame, 150);
    display_raw_frame(heart_frame, 2000);
    display_raw_frame(blank_frame, 200);
}

// -------------------------------------------------------------------
// Main
// -------------------------------------------------------------------
int main() {
    tempBuffer[0] = ' ';
    tempBufferIdx = 1;
    stdio_init_all();
    init_gpio();

    display_mode = IDLE_ANIMATION;
    anim_step = 0;
    anim_timer = to_ms_since_boot(get_absolute_time());

    bool pb1_last = 1, pb2_last = 1;

    while (true) {
        bool pb1_val = gpio_get(PB1);
        bool pb2_val = gpio_get(PB2);

        // Check both buttons first
        if ((pb1_val == 0) && (pb2_val == 0) && (pb1_last == 1 || pb2_last == 1)) {
            if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
            display_mode = EASTER_EGG;
            run_easter_egg();
            display_mode = IDLE_ANIMATION;
            anim_step = 0;
            anim_timer = to_ms_since_boot(get_absolute_time());

        } else if ((pb1_val == 0) && (pb2_val == 1) && (pb1_last == 1)) {
            if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
            display_mode = IDLE_ANIMATION;
            anim_step = 0;
            anim_timer = to_ms_since_boot(get_absolute_time());

        } else if ((pb2_val == 0) && (pb1_val == 1) && (pb2_last == 1)) {
            if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
            display_mode = BIRTHDAY_SCROLL;
            start_birthday_scroll();
        }

        pb1_last = pb1_val;
        pb2_last = pb2_val;

        // Display
        if (display_mode == IDLE_ANIMATION) {
            tick_idle_animation();
        } else if (display_mode == BIRTHDAY_SCROLL) {
            for (int i = 0; i < 100; i++) {
                disp_char(current_char);
            }
        }

        // Serial input
        char inChar = getchar_timeout_us(10);
        if (inChar != 0xFE) {
            if (inChar != '\n') {
                tempBuffer[tempBufferIdx] = inChar;
                tempBufferIdx++;
            } else {
                tempBuffer[tempBufferIdx] = 0;
                printf("Displaying String \"%s\"\n", tempBuffer);
                memccpy(birthdayString, tempBuffer, 0, 64);
                uint rc = write_name_to_flash(birthdayString);
                if (!rc) {
                    printf("wrote string \"%s\" (%d bytes) to flash\n", birthdayString, strlen(birthdayString) + 1);
                }
                counter = 0;
                tempBuffer[0] = ' ';
                tempBufferIdx = 1;
            }
        }
    }
}