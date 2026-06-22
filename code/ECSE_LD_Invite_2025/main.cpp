#include <stdio.h>
#include "pico/stdlib.h"
#include <string.h>
#include "matrix_display.hpp"
#include "pindefs.hpp"
#include "pico_flash.hpp"
#include "clw_dbgutils.h"

#define STR_BUFFER_LEN 128

// -------------------------------------------------------------------
// GPIO init
// -------------------------------------------------------------------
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
// Each element is a column, bit4 = top row, bit0 = bottom row
// -------------------------------------------------------------------

// Heart:
//  .█.█.
//  █████
//  .███.
//  ..█..
//  .....
const uint8_t heart_frame[5] = {
    0b01000,
    0b11100,
    0b01110,
    0b11100,
    0b01000
};

// Infinity (shifted down one):
//  .....
//  .█.█.
//  █.█.█
//  .█.█.
//  .....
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
    IDLE_ANIMATION = 0,  // default - heart/infinity idle loop
    BIRTHDAY_SCROLL = 1, // PB2 - scrolls birthday message
    EASTER_EGG = 2       // PB1+PB2 - H+A=heart sequence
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
// Display a raw frame for duration_ms, checking buttons each cycle
// Returns true if a button was pressed (so caller can break out)
// -------------------------------------------------------------------
bool display_frame_interruptible(const uint8_t * frame, uint32_t duration_ms) {
    uint32_t start = to_ms_since_boot(get_absolute_time());
    while (to_ms_since_boot(get_absolute_time()) - start < duration_ms) {
        disp_char(frame);
        if (!gpio_get(PB1) || !gpio_get(PB2)) {
            return true; // button pressed
        }
    }
    return false;
}

// -------------------------------------------------------------------
// Easter egg: H + A = heart, plays once then returns
// -------------------------------------------------------------------
void run_easter_egg(void) {
    display_frame_interruptible(char_to_matrix('H'), 800);
    display_frame_interruptible(blank_frame, 150);
    display_frame_interruptible(char_to_matrix('+'), 800);
    display_frame_interruptible(blank_frame, 150);
    display_frame_interruptible(char_to_matrix('A'), 800);
    display_frame_interruptible(blank_frame, 150);
    display_frame_interruptible(char_to_matrix('='), 800);
    display_frame_interruptible(blank_frame, 150);
    display_frame_interruptible(heart_frame, 2000);
    display_frame_interruptible(blank_frame, 200);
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

    // Animation state
    // 0 = showing heart, 1 = blank after heart, 2 = showing infinity, 3 = blank after infinity
    uint8_t anim_step = 0;
    uint32_t anim_timer = to_ms_since_boot(get_absolute_time());
    const uint32_t hold_ms = 1500;
    const uint32_t gap_ms  = 200;

    static bool pb1_last = 1, pb2_last = 1;

    while (true) {
        bool pb1_val = gpio_get(PB1);
        bool pb2_val = gpio_get(PB2);
        bool pb1_pressed = (pb1_last == 1 && pb1_val == 0);
        bool pb2_pressed = (pb2_last == 1 && pb2_val == 0);

        // --- Button handling ---
        if (pb1_pressed && pb2_pressed) {
            // Both: easter egg
if ((pb1_val == 0) && (pb2_val == 0)) {
    // Both held: easter egg (only trigger once on initial press)
    if (pb1_last == 1 || pb2_last == 1) {
        if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
        display_mode = EASTER_EGG;
        run_easter_egg();
        display_mode = IDLE_ANIMATION;
        anim_step = 0;
        anim_timer = to_ms_since_boot(get_absolute_time());
    }
} else if (pb1_pressed) {
    // PB1 only: go to idle animation
    if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
    display_mode = IDLE_ANIMATION;
    anim_step = 0;
    anim_timer = to_ms_since_boot(get_absolute_time());
} else if (pb2_pressed) {
    // PB2 only: birthday scroll
    if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
    display_mode = BIRTHDAY_SCROLL;
    start_birthday_scroll();
}

        } else if (pb1_pressed && pb2_val == 1) {
            // PB1 only: go to idle animation
            if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
            display_mode = IDLE_ANIMATION;
            anim_step = 0;
            anim_timer = to_ms_since_boot(get_absolute_time());

        } else if (pb2_pressed && pb1_val == 1) {
            // PB2 only: birthday scroll
            if (display_mode == BIRTHDAY_SCROLL) stop_birthday_scroll();
            display_mode = BIRTHDAY_SCROLL;
            start_birthday_scroll();
        }

        pb1_last = pb1_val;
        pb2_last = pb2_val;

        // --- Display logic ---
        if (display_mode == IDLE_ANIMATION) {
            uint32_t now = to_ms_since_boot(get_absolute_time());
            uint32_t elapsed = now - anim_timer;

            if (anim_step == 0) {
                disp_char(heart_frame);
                if (elapsed >= hold_ms) { anim_step = 1; anim_timer = now; }
            } else if (anim_step == 1) {
                disp_char(blank_frame);
                if (elapsed >= gap_ms)  { anim_step = 2; anim_timer = now; }
            } else if (anim_step == 2) {
                disp_char(infinity_frame);
                if (elapsed >= hold_ms) { anim_step = 3; anim_timer = now; }
            } else if (anim_step == 3) {
                disp_char(blank_frame);
                if (elapsed >= gap_ms)  { anim_step = 0; anim_timer = now; }
            }

        } else if (display_mode == BIRTHDAY_SCROLL) {
            for (int i = 0; i < 100; i++) {
                disp_char(current_char);
            }
        }

        // --- Serial input ---
        char inChar = getchar_timeout_us(10);
        if (inChar != 0xFE) {
            if (inChar != '\n') {
                tempBuffer[tempBufferIdx] = inChar;
                tempBufferIdx++;
            } else {
                tempBuffer[tempBufferIdx] = 0;
                printf("Displaying String \"%s\"\n", tempBuffer);
                memccpy(birthdayString, tempBuffer, 0, 64);
                write_name_to_flash(birthdayString);
                counter = 0;
                tempBuffer[0] = ' ';
                tempBufferIdx = 1;
            }
        }
    }
}