/* LCD masks, from drastic-ui-plus by lincolnpomper. See CREDITS.md. The menu
   selection and lcd_grid_fill are ours. */
#include "lcd_grid.h"
#include "lcd_mask.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct lcd_grid_mask {
    SDL_Texture *texture;
    int width, height;
};

static struct {
    enum lcd_filter filter;
    unsigned generation;
    struct lcd_mask_settings settings;
    struct lcd_grid_mask masks[2];
} lcd_grid;

static double read_lcd_parameter(const char *name, double fallback, double max) {
    const char *value = getenv(name);
    if (!value || !*value) return fallback;
    char *end;
    double number = strtod(value, &end);
    return *end == '\0' && isfinite(number) && number >= 1 && number <= max
        ? number : fallback;
}

static void lcd_grid_set_intensity(enum lcd_intensity intensity) {
    /* Keep Original as the default for each filter. */
    unsigned percent = 62;
    double strength = 1.0;
    if (intensity == LCD_SOFT) {
        percent = 85;
        strength = 0.5;
    } else if (intensity == LCD_MEDIUM) {
        percent = 75;
        strength = 0.75;
    } else if (intensity == LCD_STRONG) {
        percent = 50;
        strength = 2.0;
    }
    lcd_grid.settings.line_brightness = (255 * percent + 50) / 100;
    lcd_grid.settings.crossing_brightness = (255 * percent * percent + 5000) / 10000;
    lcd_grid.settings.column_depth =
        strength / (read_lcd_parameter("FUN_LCD_BRIGHTEN_LCD", 4, 12) + 1);
    lcd_grid.settings.row_depth =
        strength / (read_lcd_parameter("FUN_LCD_BRIGHTEN_SCANLINES", 16, 32) + 1);
}

void lcd_grid_init(int native_width, int native_height) {
    const char *shader = getenv("FUN_LCD_FILTER");
    lcd_grid.filter = LCD_OFF;
    if (shader) {
        if (!strcmp(shader, "lcd3x") || !strcmp(shader, "lcd-grid"))
            lcd_grid.filter = LCD_GRID;
        else if (!strcmp(shader, "retroarch-lcd1x"))
            lcd_grid.filter = LCD_1X;
        else if (!strcmp(shader, "retroarch-lcd3x"))
            lcd_grid.filter = LCD_3X;
    }
    const char *intensity = getenv("FUN_LCD_INTENSITY");
    enum lcd_intensity level = LCD_ORIGINAL;
    if (intensity && !strcmp(intensity, "soft")) level = LCD_SOFT;
    else if (intensity && !strcmp(intensity, "medium")) level = LCD_MEDIUM;
    else if (intensity && !strcmp(intensity, "strong")) level = LCD_STRONG;
    lcd_grid.settings.native_width = native_width;
    lcd_grid.settings.native_height = native_height;
    lcd_grid_set_intensity(level);
    lcd_grid.generation++;
}

void lcd_grid_select(enum lcd_filter filter, enum lcd_intensity intensity) {
    lcd_grid.filter = filter;
    lcd_grid_set_intensity(intensity);
    lcd_grid_clear_cache();
    lcd_grid.generation++;
}

bool lcd_grid_is_enabled(void) {
    return lcd_grid.filter != LCD_OFF;
}

unsigned lcd_grid_generation(void) {
    return lcd_grid.generation;
}

void lcd_grid_clear_cache(void) {
    for (int screen = 0; screen < 2; screen++) {
        struct lcd_grid_mask *mask = &lcd_grid.masks[screen];
        if (mask->texture) SDL_DestroyTexture(mask->texture);
        *mask = (struct lcd_grid_mask){0};
    }
}

bool lcd_grid_fill(uint32_t *pixels, int width, int height) {
    const struct lcd_mask_settings *settings = &lcd_grid.settings;
    switch (lcd_grid.filter) {
    case LCD_GRID: fill_lcd_grid_mask(pixels, width, height, settings); return true;
    case LCD_1X:   return fill_lcd1x_mask(pixels, width, height, settings);
    case LCD_3X:   return fill_lcd3x_mask(pixels, width, height, settings);
    default:       return false;
    }
}

/* Cache the native-pixel pattern at the destination size. Each frame
   multiplies the game image by the mask with a single SDL blit. */
void draw_lcd_grid(SDL_Renderer *renderer, const SDL_Rect *rect, int screen,
                          int (*render_copy)(SDL_Renderer *, SDL_Texture *,
                                             const SDL_Rect *, const SDL_Rect *)) {
    if (!lcd_grid_is_enabled() || rect->w <= 0 || rect->h <= 0) return;

    int width = rect->w, height = rect->h;
    struct lcd_grid_mask *mask = &lcd_grid.masks[screen];
    if (mask->width != width || mask->height != height) {
        if (mask->texture) SDL_DestroyTexture(mask->texture);
        *mask = (struct lcd_grid_mask){.width = width, .height = height};

        uint32_t *pixels = malloc((size_t)width * height * sizeof(*pixels));
        if (!pixels) return;

        if (!lcd_grid_fill(pixels, width, height)) {
            free(pixels);
            return;
        }

        SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                                 SDL_TEXTUREACCESS_STATIC, width, height);
        if (texture && SDL_UpdateTexture(texture, NULL, pixels, width * sizeof(*pixels)) == 0 &&
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_MOD) == 0) {
            mask->texture = texture;
        } else if (texture) {
            SDL_DestroyTexture(texture);
        }
        free(pixels);
    }
    if (mask->texture) render_copy(renderer, mask->texture, NULL, rect);
}
