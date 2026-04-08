#include "game.h"

#include <locale.h>

void vector3d_zero(struct vector3d_t *vec) {
    vec->x = 0;
    vec->y = 0;
    vec->z = 0;
}

int get_rand(int min, int max) { return rand() % (max - min + 1) + min; }

float get_randf(float a, float b) {
    float random = ((float)rand()) / (float)RAND_MAX;
    float diff   = b - a;
    float r      = random * diff;
    return a + r;
}

int utf8_from_wide(const wchar_t *src, char *dst, size_t dst_size) {
    if (!src || !dst || dst_size == 0) {
        return 0;
    }

    size_t written = wcstombs(dst, src, dst_size - 1);
    if (written == (size_t)-1) {
        dst[0] = '\0';
        return 0;
    }

    dst[written] = '\0';
    return 1;
}

char *utf8_alloc_from_wide(const wchar_t *src) {
    if (!src) {
        return NULL;
    }

    size_t bytes = wcstombs(NULL, src, 0);
    if (bytes == (size_t)-1) {
        return NULL;
    }

    char *out = (char *)malloc(bytes + 1);
    if (!out) {
        return NULL;
    }

    if (wcstombs(out, src, bytes + 1) == (size_t)-1) {
        free(out);
        return NULL;
    }

    return out;
}

void utf8_free(char *text) { free(text); }

void colorref_to_rgb(COLORREF color, Uint8 *r, Uint8 *g, Uint8 *b) {
    if (r) {
        *r = (Uint8)((color >> 16) & 0xFF);
    }
    if (g) {
        *g = (Uint8)((color >> 8) & 0xFF);
    }
    if (b) {
        *b = (Uint8)(color & 0xFF);
    }
}

HFONT create_font(const wchar_t *name, int size) {
    (void)name;

    static const char *fallbacks[] = {
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansBengali-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
    };

    struct font_t *font = (struct font_t *)calloc(1, sizeof(struct font_t));
    if (!font) {
        return NULL;
    }

    const char *env_font_path = SDL_getenv("MTG_FONT_PATH");

    if (env_font_path && env_font_path[0]) {
        font->ttf = TTF_OpenFont(env_font_path, (float)size);
    }

    if (!font->ttf) {
        for (size_t i = 0; i < sizeof(fallbacks) / sizeof(fallbacks[0]); i++) {
            font->ttf = TTF_OpenFont(fallbacks[i], (float)size);
            if (font->ttf) {
                break;
            }
        }
    }

    if (!font->ttf) {
        SDL_Log("Unable to load font. Set MTG_FONT_PATH to a valid TTF file.");
        free(font);
        return NULL;
    }

    font->size = size;
    return font;
}

void font_delete(HFONT font) {
    if (!font) {
        return;
    }

    if (font->ttf) {
        TTF_CloseFont(font->ttf);
        font->ttf = NULL;
    }

    free(font);
}
