#include "game.h"

void graphics_clear() { game->draw_count = 0; }

void graphics_draw(struct draw_t *args) {
    if (game->draw_count >= game->draw_max) {
        return;
    }

    struct draw_t *draw = &game->draw_list[game->draw_count];
    memcpy(draw, args, sizeof(struct draw_t));
    game->draw_count++;
}

void graphics_draw_rect(HDC hdc, RECT *rect, COLORREF color) {
    Uint8 r;
    Uint8 g;
    Uint8 b;
    colorref_to_rgb(color, &r, &g, &b);

    SDL_SetRenderDrawColor(hdc, r, g, b, 255);

    SDL_FRect rct;
    rct.x = ((-game->view_x) + rect->left);
    rct.y = (float)rect->top;
    rct.w = (float)(rect->right - rect->left);
    rct.h = (float)(rect->bottom - rect->top);

    SDL_RenderRect(hdc, &rct);
}

void graphics_draw_surface(HDC hdc, HBITMAP bitmap, int x, int y, int w, int h, int src_x, int src_y, int src_w, int src_h, int flip, COLORREF key) {
    (void)key;

    if (!hdc || !bitmap || w <= 0 || h <= 0 || src_w <= 0 || src_h <= 0) {
        return;
    }

    SDL_FRect src;
    src.x = (float)src_x;
    src.y = (float)src_y;
    src.w = (float)src_w;
    src.h = (float)src_h;

    SDL_FRect dst;
    dst.x = (float)x;
    dst.y = (float)y;
    dst.w = (float)w;
    dst.h = (float)h;

    if (flip) {
        SDL_RenderTextureRotated(hdc, bitmap, &src, &dst, 0.0, NULL, SDL_FLIP_HORIZONTAL);
    } else {
        SDL_RenderTexture(hdc, bitmap, &src, &dst);
    }
}

int compare_draw(const void *l, const void *r) {
    const struct draw_t *a = (const struct draw_t *)l;
    const struct draw_t *b = (const struct draw_t *)r;
    if (a->draw_top)
        return 1;
    else if (b->draw_top)
        return -1;
    if (a->position.z == b->position.z)
        return 0;
    else if (a->position.z < b->position.z)
        return -1;
    return 1;
}

void graphics_swap_buffer(HDC hdc, RECT *rect) {
    (void)rect;

    // draw list (sorted by z/depth value of position)
    qsort(game->draw_list, game->draw_count, sizeof(struct draw_t), compare_draw);

    for (int i = 0; i < game->draw_count; i++) {
        struct draw_t *draw = &game->draw_list[i];

        float depth = draw->position.z;

        // to prevent flicker (same z position)
        if (!draw->draw_top) {
            for (int j = 0; j < game->draw_count; j++) {
                struct draw_t *jdraw = &game->draw_list[j];
                float diff           = jdraw->position.z - depth;
                if (diff < 1) {
                    depth += 1;
                }
            }
        }

        float x = (-game->view_x) + draw->position.x;
        float y = draw->position.y + depth;

        graphics_draw_surface(hdc, draw->hbitmap, (int)x, (int)(y - draw->height), draw->width, draw->height, draw->src_x, draw->src_y,
                              draw->src_width, draw->src_height, draw->flip, draw->color_mask);
    }
}

void graphics_draw_lifebar(HDC hdc, int x, int y, int height, int width, float life) {
    int life_bar_y     = y;
    int life_bar_x     = x;
    int life_bar_width = width;

    if (life < 0) {
        life = 0;
    }
    if (life > 100) {
        life = 100;
    }

    int dx_life = life * ((float)life_bar_width / 100.0f);

    SDL_FRect fill_rect;
    fill_rect.x = (float)life_bar_x;
    fill_rect.y = (float)life_bar_y;
    fill_rect.w = (float)dx_life;
    fill_rect.h = (float)height;

    SDL_SetRenderDrawColor(hdc, 255, 255, 0, 255);
    SDL_RenderFillRect(hdc, &fill_rect);

    SDL_FRect border_rect;
    border_rect.x = (float)life_bar_x;
    border_rect.y = (float)life_bar_y;
    border_rect.w = (float)life_bar_width;
    border_rect.h = (float)height;

    SDL_SetRenderDrawColor(hdc, 255, 255, 255, 255);
    SDL_RenderRect(hdc, &border_rect);
}
