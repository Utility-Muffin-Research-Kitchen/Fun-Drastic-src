/* Run with SDL's software renderer; no emulator or display is needed. */
#include <assert.h>
#include <stdio.h>
#include "../src/lcd_grid.h"

static void check_mask(SDL_Renderer *renderer, enum lcd_filter filter,
                       enum lcd_intensity preset, unsigned line, unsigned crossing) {
    lcd_grid_select(filter, preset);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);
    SDL_Rect rect = {0, 0, 1024, 768};
    draw_lcd_grid(renderer, &rect, 0, SDL_RenderCopy);
    uint32_t *pixels = malloc(1024 * 768 * sizeof(*pixels));
    assert(pixels);
    assert(SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGBA8888,
                                pixels, 1024 * sizeof(*pixels)) == 0);
    for (int y = 0; y < 768; ++y) {
        for (int x = 0; x < 1024; ++x) {
            unsigned expected = !lcd_grid_is_enabled() ? 255 :
                (x % 4 == 0 && y % 4 == 0) ? crossing :
                (x % 4 == 0 || y % 4 == 0) ? line : 255;
            uint32_t pixel = pixels[y * 1024 + x];
            assert((pixel >> 24) == expected);
            assert(((pixel >> 16) & 255) == expected);
            assert(((pixel >> 8) & 255) == expected);
        }
    }
    free(pixels);
}

static void check_periodic_mask(SDL_Renderer *renderer, enum lcd_filter filter,
                                 enum lcd_intensity preset, const uint32_t expected[4]) {
    lcd_grid_select(filter, preset);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);
    SDL_Rect screen = {0, 0, 1024, 768};
    SDL_Rect first_row = {0, 0, 4, 1};
    uint32_t pixels[4];
    draw_lcd_grid(renderer, &screen, 0, SDL_RenderCopy);
    assert(SDL_RenderReadPixels(renderer, &first_row, SDL_PIXELFORMAT_RGBA8888,
                                pixels, sizeof(pixels)) == 0);
    // Expected mask values for white at the first four 4x sample centers.
    for (int x = 0; x < 4; x++) assert(pixels[x] == expected[x]);
}

int main(void) {
    unsetenv("FUN_LCD_BRIGHTEN_SCANLINES");
    unsetenv("FUN_LCD_BRIGHTEN_LCD");
    assert(SDL_Init(0) == 0);
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 1024, 768, 32,
                                                        SDL_PIXELFORMAT_RGBA8888);
    assert(surface);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer);
    lcd_grid_init(256, 192);
    assert(!lcd_grid_is_enabled());
    for (enum lcd_filter filter = LCD_GRID; ; filter = LCD_OFF) {
        check_mask(renderer, filter, LCD_SOFT, 217, 184);
        check_mask(renderer, filter, LCD_MEDIUM, 191, 143);
        check_mask(renderer, filter, LCD_ORIGINAL, 158, 98);
        check_mask(renderer, filter, LCD_STRONG, 128, 64);
        if (filter == LCD_OFF) break;
    }
    check_periodic_mask(renderer, LCD_1X, LCD_SOFT,
                        (const uint32_t[]){0xd2d2d2ff, 0xf5f5f5ff, 0xf5f5f5ff, 0xd2d2d2ff});
    check_periodic_mask(renderer, LCD_1X, LCD_MEDIUM,
                        (const uint32_t[]){0xbbbbbbff, 0xf1f1f1ff, 0xf1f1f1ff, 0xbbbbbbff});
    check_periodic_mask(renderer, LCD_1X, LCD_ORIGINAL,
                        (const uint32_t[]){0xa5a5a5ff, 0xecececff, 0xecececff, 0xa5a5a5ff});
    check_periodic_mask(renderer, LCD_1X, LCD_STRONG,
                        (const uint32_t[]){0x4e4e4eff, 0xd9d9d9ff, 0xd9d9d9ff, 0x4e4e4eff});
    check_periodic_mask(renderer, LCD_3X, LCD_SOFT,
                        (const uint32_t[]){0xf5eacbff, 0xd2fcddff, 0xd2ddfcff, 0xf5cbeaff});
    check_periodic_mask(renderer, LCD_3X, LCD_MEDIUM,
                        (const uint32_t[]){0xf1e0b1ff, 0xbbfaccff, 0xbbccfaff, 0xf1b1e0ff});
    check_periodic_mask(renderer, LCD_3X, LCD_ORIGINAL,
                        (const uint32_t[]){0xecd598ff, 0xa5f9bcff, 0xa5bcf9ff, 0xec98d5ff});
    check_periodic_mask(renderer, LCD_3X, LCD_STRONG,
                        (const uint32_t[]){0xd9ad35ff, 0x4ef37aff, 0x4e7af3ff, 0xd935adff});
    setenv("FUN_LCD_BRIGHTEN_SCANLINES", "1.0", 1);
    check_periodic_mask(renderer, LCD_1X, LCD_ORIGINAL,
                        (const uint32_t[]){0x8f8f8fff, 0xcdcdcdff, 0xcdcdcdff, 0x8f8f8fff});
    setenv("FUN_LCD_BRIGHTEN_SCANLINES", "nan", 1);
    setenv("FUN_LCD_BRIGHTEN_LCD", "1.0", 1);
    check_periodic_mask(renderer, LCD_1X, LCD_ORIGINAL,
                        (const uint32_t[]){0x252525ff, 0xd6d6d6ff, 0xd6d6d6ff, 0x252525ff});
    setenv("FUN_LCD_BRIGHTEN_SCANLINES", "1.5", 1);
    check_periodic_mask(renderer, LCD_1X, LCD_STRONG,
                        (const uint32_t[]){0xff, 0x8a8a8aff, 0x8a8a8aff, 0xff});
    lcd_grid_clear_cache();
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    SDL_Quit();
    puts("PASS: all output pixels, four intensities, disabled filter and LCD1x/LCD3x masks");
}
