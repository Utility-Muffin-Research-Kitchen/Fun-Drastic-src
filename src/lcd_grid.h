/* LCD masks, from drastic-ui-plus by lincolnpomper. See CREDITS.md. */
#ifndef FUN_LCD_GRID_H
#define FUN_LCD_GRID_H

#include <SDL2/SDL.h>
#include <stdbool.h>

enum lcd_filter { LCD_OFF, LCD_GRID, LCD_1X, LCD_3X, LCD_FILTERS };
enum lcd_intensity { LCD_SOFT, LCD_MEDIUM, LCD_ORIGINAL, LCD_STRONG, LCD_INTENSITIES };

/* Settings from the environment (FUN_LCD_*); lcd_grid_select overrides them. */
void lcd_grid_init(int native_width, int native_height);
void lcd_grid_select(enum lcd_filter filter, enum lcd_intensity intensity);
bool lcd_grid_is_enabled(void);
/* Changes whenever a cached mask has to be made again. */
unsigned lcd_grid_generation(void);
void lcd_grid_clear_cache(void);
/* The mask itself, RGBA8888, for a presenter that isn't an SDL renderer. */
bool lcd_grid_fill(uint32_t *pixels, int width, int height);
void draw_lcd_grid(SDL_Renderer *renderer, const SDL_Rect *rect, int screen,
                   int (*render_copy)(SDL_Renderer *, SDL_Texture *,
                                      const SDL_Rect *, const SDL_Rect *));

#endif
