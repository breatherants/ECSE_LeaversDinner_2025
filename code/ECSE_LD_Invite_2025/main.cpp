#include <stdio.h>
#include "pico/stdlib.h"
#include <string.h>
#include "matrix_display.hpp"
#include "pindefs.hpp"
#include "pico_flash.hpp"
#include "clw_dbgutils.h"
#define STR_BUFFER_LEN 128

void init_gpio(void){
    gpio_init_mask(MASK_ALL_COLS|MASK_ALL_ROWS);
    gpio_set_dir_masked(MASK_ALL_COLS|MASK_ALL_ROWS, MASK_ALL_COLS|MASK_ALL_ROWS);
    gpio_put_masked(MASK_ALL_ROWS,MASK_ALL_ROWS);
    gpio_set_drive_strength(LED_C1, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C2, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C3, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C4, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(LED_C5, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_dir(PB1,0);
    gpio_set_dir(PB2,0);
    gpio_pull_up(PB1);
    gpio_pull_up(PB2);
}

uint counter = 0;
uint scroll_count = 0;
const uint8_t * current_char;

enum disp_mode {
    BIRTHDAY = 0,   // PB2 - scrolls birthday message
    ANIMATION = 1,  // PB1 - heart flash + infinity
    EASTER = 2      // PB1+PB2 - easter egg
};

disp_mode display_mode = BIRTHDAY;

// -------------------------------------------------------------------
// Strings
// -------------------------------------------------------------------
char birthdayString[STR_BUFFER_LEN]  = " Happy Birthday Helena I love you";
char easterEggStr[STR_BUFFER_LEN]    = " H + A = \x80";  // \x80 = heart icon
char tempBuffer[STR_BUFFER_LEN]      = {0};

char * strings[] = {
    birthdayString,
    birthdayString, // placeholder - animation mode doesn't scroll
    easterEggStr
};

uint8_t tempBufferIdx = 0;

// -------------------------------------------------------------------
// 5x5 raw frames for animation
// Each array is {col0, col1, col2, col3, col4}
// bit4 = top row, bit0 = bottom row
// -------------------------------------------------------------------

// Heart shape
//  .█.█.
//  █████
//  █████
//  .███.
//  ..█..
const uint8_t heart_frame[5] = {
    0b01000,  // col 0: row 1
    0b11100,  // col 1: rows 0,1,2
    0b01110,  // col 2: rows 1,2,3
    0b11100,  // col 3: rows 0,1,2
    0b01000   // col 4: row 1
};

// Infinity symbol
//  .█.█.
//  █.█.█
//  .█.█.
//  .....
//  .....
const uint8_t infinity_frame[5] = {
    0b00100,  // col 0
    0b01010,  // col 1
    0b00100,  // col 2
    0b01010,  // col 3
    0b00100   // col 4
};

const uint8_t blank_frame[5] = {0,0,0,0,0};

// -------------------------------------------------------------------
// Display a raw frame repeatedly for duration_ms
// -------------------------------------------------------------------
void display_raw_frame(const uint8_t * frame, uint32_t duration_ms) {
    uint32_t start = to_ms_since_boot(get_absolute_time());
    while (to_ms_since_boot(get_absolute_time()) - start < duration_ms) {
        disp_char(frame);
    }
}

// -------------------------------------------------------------------
// Run the heart flash + infinity animation (called when PB1 pressed)
// -------------------------------------------------------------------
void run_animation(void) {
    // Flash heart 3 times
    for (int i = 0; i < 3; i++) {
        display_raw_frame(heart_frame, 400);
        display_raw_frame(blank_frame, 200);
    }
    // Show heart solid briefly
    display_raw_frame(heart_frame, 600);
    // Fade to blank
    display_raw_frame(blank_frame, 300);
    // Pulse infinity a few times
    for (int i = 0; i < 4; i++) {
        display_raw_frame(infinity_frame, 400);
        display_raw_frame(blank_frame, 200);
    }
    // Hold infinity
    display_raw_frame(infinity_frame, 800);
    display_raw_frame(blank_frame, 300);
}

// -------------------------------------------------------------------
// Scrolling helpers (unchanged from original)
// -------------------------------------------------------------------
void scroll_screen(void){
    scroll_chars();
    scroll_count++;
    if(scroll_count==7){
        counter = (counter+1) % strlen(strings[display_mode]);
        const uint8_t * disp_char_ptr = char_to_matrix(strings[display_mode][counter]);
        add_char_to_scroll(disp_char_ptr);
        current_char = scroll_buff;
        scroll_count=5-((disp_char_ptr[0]&0xE0)>>5);
    }
}

void screen_start(void){
    const uint8_t * disp_char_ptr = char_to_matrix(strings[display_mode][counter]);
    add_char_to_scroll(disp_char_ptr);
    current_char = scroll_buff;
    scroll_count=5-((disp_char_ptr[0]&0xE0)>>5);
}

repeating_timer_t scroll_timer = {0};
bool scroll_timer_cb(repeating_timer_t * timer){
    if (display_mode != ANIMATION) {
        scroll_screen();
    }
    return true;
}

void print_info(void){
    printf("------------------------------------------------\n");
    printf("Happy Birthday Helena!\n");
    printf("------------------------------------------------\n");
    printf("PB2 = Birthday message scroll\n");
    printf("PB1 = Heart animation\n");
    printf("PB1+PB2 = Easter egg\n");
    printf("------------------------------------------------\n");
}

// -------------------------------------------------------------------
// Main
// -------------------------------------------------------------------
int main()
{
    tempBuffer[0] = ' ';
    tempBufferIdx = 1;
    stdio_init_all();
    init_gpio();
    display_mode = BIRTHDAY;
    screen_start();
    current_char = scroll_buff;
    add_repeating_timer_ms(-100, scroll_timer_cb, 0, &scroll_timer);

    while (true) {
        static bool pb1_last = 1, pb2_last = 1;
        bool pb1_val = gpio_get(PB1);
        bool pb2_val = gpio_get(PB2);

        if ((pb1_last != pb1_val) || (pb2_last != pb2_val)) {

            if ((pb1_val == 0) && (pb2_val == 0)) {
            if ((pb1_val == 0) && (pb2_val == 0)) {
    display_mode = ANIMATION;
    cancel_repeating_timer(&scroll_timer);
    // Show H
    display_raw_frame(char_to_matrix('H'), 800);
    display_raw_frame(blank_frame, 200);
    // Show +
    display_raw_frame(char_to_matrix('+'), 800);
    display_raw_frame(blank_frame, 200);
    // Show A
    display_raw_frame(char_to_matrix('A'), 800);
    display_raw_frame(blank_frame, 200);
    // Show =
    display_raw_frame(char_to_matrix('='), 800);
    display_raw_frame(blank_frame, 200);
    // Show heart
    display_raw_frame(heart_frame, 1500);
    display_raw_frame(blank_frame, 200);
    // Return to birthday scroll
    display_mode = BIRTHDAY;
    counter = 0;
    screen_start();
    current_char = scroll_buff;
    add_repeating_timer_ms(-100, scroll_timer_cb, 0, &scroll_timer);
}

            } else if (pb1_val == 0) {
                // PB1: heart + infinity animation
                display_mode = ANIMATION;
                cancel_repeating_timer(&scroll_timer);
                run_animation();
                // After animation, return to birthday scroll
                display_mode = BIRTHDAY;
                counter = 0;
                screen_start();
                add_repeating_timer_ms(-100, scroll_timer_cb, 0, &scroll_timer);

            } else if (pb2_val == 0) {
                // PB2: birthday message scroll
                display_mode = BIRTHDAY;
                counter = 0;
                const uint8_t * disp_char_ptr = char_to_matrix(strings[display_mode][counter]);
                add_char_to_scroll_start(disp_char_ptr);
                add_char_to_scroll(disp_char_ptr);
                scroll_count = 5-((disp_char_ptr[0]&0xE0)>>5);
                print_info();
            }
        }

        pb1_last = pb1_val;
        pb2_last = pb2_val;

        if (display_mode != ANIMATION) {
            for (int i = 0; i < 100; i++) {
                disp_char(current_char);
            }
        }

        // Serial input to update birthday message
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
                    printf("wrote string \"%s\" (%d bytes) to flash\n", birthdayString, strlen(birthdayString)+1);
                }
                counter = 0;
                tempBuffer[0] = ' ';
                tempBufferIdx = 1;
            }
        }
    }
}
