#include "game.h"

#include <locale.h>

struct game_t *game;

const float PI               = 22.0f / 7.0f;
static int player_can_attack = 1;

static int game_init_window();
static void game_spawn_enemies();
static void game_draw_debug(HDC hdc);
static void game_reset_player();
static void game_begin_boss_intro();
static void game_handle_event(const SDL_Event *event);
static void game_draw_text(HDC hdc, HFONT font, const wchar_t *text, float x, float y, COLORREF color);
static void game_draw_text_centered(HDC hdc, HFONT font, const wchar_t *text, RECT *rect, COLORREF color);
static HGDIOBJ game_load_image(const wchar_t *path, int use_color_key, COLORREF key);

void game_start_cutscene(float duration);

static int game_init_window() {
    game->height     = 668;
    game->width      = 1024;
    game->top_margin = 30;

    SDL_strlcpy(game->title, "Cadillacs & Dinosaurs", sizeof(game->title));

    game->window = SDL_CreateWindow(game->title, game->width, game->height, SDL_WINDOW_RESIZABLE);
    if (!game->window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return 0;
    }

    game->renderer = SDL_CreateRenderer(game->window, NULL);
    if (!game->renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(game->window);
        game->window = NULL;
        return 0;
    }

    (void)SDL_SetRenderDrawBlendMode(game->renderer, SDL_BLENDMODE_BLEND);
    return 1;
}

static HGDIOBJ game_load_image(const wchar_t *path, int use_color_key, COLORREF key) {
    char utf8_path[512];
    if (!utf8_from_wide(path, utf8_path, sizeof(utf8_path))) {
        SDL_Log("Path conversion failed");
        return NULL;
    }

    SDL_Surface *surface = SDL_LoadBMP(utf8_path);
    if (!surface) {
        SDL_Log("SDL_LoadBMP failed for %s: %s", utf8_path, SDL_GetError());
        return NULL;
    }

    if (use_color_key) {
        Uint8 r;
        Uint8 g;
        Uint8 b;
        colorref_to_rgb(key, &r, &g, &b);
        Uint32 mapped_key = SDL_MapSurfaceRGB(surface, r, g, b);
        (void)SDL_SetSurfaceColorKey(surface, true, mapped_key);
    }

    SDL_Texture *texture = SDL_CreateTextureFromSurface(game->renderer, surface);
    SDL_DestroySurface(surface);

    if (!texture) {
        SDL_Log("SDL_CreateTextureFromSurface failed for %s: %s", utf8_path, SDL_GetError());
        return NULL;
    }

    (void)SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    return texture;
}

void game_load_resources() {
    game->bmp_bg              = game_load_image(L"./ep-5.bmp", 1, RGB(255, 174, 201));
    game->bmp_bg_far          = game_load_image(L"./ep-5-far.bmp", 0, 0);
    game->bmp_level_layers[0] = game_load_image(L"./ep-5-layer.bmp", 1, RGB(255, 174, 201));

    game->bmp_text = game_load_image(L"./smack.bmp", 1, RGB(0, 0, 248));

    game->level_fire                 = sprite_new(L"./ep-5-animation.bmp", 320, 224, 1.0f);
    game->level_fire->frames_per_row = 4;
    sprite_add_animation(game->level_fire, L"fire", 0, 3, 0);
    sprite_set_animation(game->level_fire, L"fire");

    game->bmp_avatar_player = game_load_image(L"./jack.bmp", 0, 0);

    game->font     = create_font(L"Arial", 20);
    game->font_big = create_font(L"Arial", 42);

    game->fx_punch.sprite                 = sprite_new(L"./punch.bmp", 120, 120, 1.4f);
    game->fx_punch.sprite->frames_per_row = 4;
    game->fx_punch.anim                   = sprite_add_animation(game->fx_punch.sprite, L"punch1", 0, 3, 0);
    game->fx_punch.sprite->draw_top       = 1;
    game->fx_punch.draw_punch             = 0;
    vector3d_zero(&game->fx_punch.pos);

    game->fx_blood.sprite                 = sprite_new(L"./blood.bmp", 120, 120, 1.2f);
    game->fx_blood.sprite->frames_per_row = 4;
    game->fx_blood.anim                   = sprite_add_animation(game->fx_blood.sprite, L"punch1", 0, 6, 0);
    game->fx_blood.anim->speed            = 1.5f;
    game->fx_blood.sprite->draw_top       = 1;
    game->fx_blood.draw_punch             = 0;
    vector3d_zero(&game->fx_blood.pos);

    game->fx_smack_time = 0;
    game->fx_smack_x    = 0;
    game->fx_smack_y    = 0;
}

void game_start_new() {
    game->view_x     = 0;
    game->view_x_far = 0;

    for (int i = 0; i < game->enemy_count; i++) {
        enemy_cleanup(&game->enemies[i]);
    }
    game->enemy_count = 0;

    game->time_text_blink    = 0;
    game->intro_time         = 300;
    game->cutscene_time      = 0;
    game->cutscene_triggered = 0;
    game->boss_intro_started = 0;
    game->spawn_trigger      = 0;

    game->fx_punch.draw_punch = 0;
    game->fx_blood.draw_punch = 0;
    game->fx_smack_time       = 0;

    memset(game->keyboard_state, 0, sizeof(game->keyboard_state));
    player_can_attack = 1;

    game_reset_player();
    game_spawn_enemies();

    game->state = GAME_STATE_INTRO;
}

void game_start_cutscene(float duration) {
    if (duration <= 0) {
        return;
    }

    game->cutscene_triggered      = 1;
    game->cutscene_time           = duration;
    game->time_text_blink         = 0;
    game->state                   = GAME_STATE_CUTSCENE;
    game->player->base.velocity.x = 0;
    game->player->base.velocity.z = 0;

    if (game->player->base.on_ground) {
        player_set_state(game->player, CHARACTER_STATE_IDLE);
    }
}

static void game_begin_boss_intro() {
    if (game->boss_intro_started) {
        return;
    }

    for (int i = 0; i < game->enemy_count; i++) {
        struct enemy_t *enemy = &game->enemies[i];
        if (enemy->type == ENEMY_TYPE_BUTCHER && enemy->base.health > 0 && !enemy->marked_for_delete) {
            enemy->intro_lock_time   = 120;
            enemy->engaging          = 0;
            enemy->base.state        = CHARACTER_STATE_RUNNING;
            game->boss_intro_started = 1;
            return;
        }
    }
}

int game_init() {
    setlocale(LC_ALL, "");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 0;
    }

    if (!TTF_Init()) {
        SDL_Log("TTF_Init failed: %s", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    game = (struct game_t *)calloc(1, sizeof(struct game_t));
    if (!game) {
        TTF_Quit();
        SDL_Quit();
        return 0;
    }

    if (!game_init_window()) {
        free(game);
        game = NULL;
        TTF_Quit();
        SDL_Quit();
        return 0;
    }

    srand((unsigned int)SDL_GetTicks());

    game_load_resources();

    game->draw_max   = 100;
    game->draw_list  = (struct draw_t *)malloc(sizeof(struct draw_t) * game->draw_max);
    game->draw_count = 0;

    game->time_text_blink    = 0;
    game->intro_time         = 300;
    game->cutscene_time      = 0;
    game->cutscene_triggered = 0;
    game->boss_intro_started = 0;

    game->max_z = 70;
    game->min_z = -70;

    game->view_x     = 0.0f;
    game->view_x_far = 0.0f;

    game->max_view_x = 0;

    game->ground_y = 520;
    game->gravity  = 0.8f;

    game->state = GAME_STATE_MENU;

    game->player = player_new();

    game->enemy_max   = 100;
    game->enemies     = (struct enemy_t *)malloc(sizeof(struct enemy_t) * game->enemy_max);
    game->enemy_count = 0;

    game->spawn_trigger = 0;
    game->running       = 1;

    memset(game->keyboard_state, 0, sizeof(game->keyboard_state));

    return 1;
}

static void game_spawn_enemies() {
    enemy_spawn(10, 40, ENEMY_TYPE_FERRIS);

    enemy_spawn(800, 80, ENEMY_TYPE_GNEISS);
    enemy_spawn(900, -50, ENEMY_TYPE_GNEISS);

    enemy_spawn(1000, 80, ENEMY_TYPE_FERRIS);
    enemy_spawn(1150, 0, ENEMY_TYPE_GNEISS);

    enemy_spawn(1200, 80, ENEMY_TYPE_FERRIS);
    enemy_spawn(1350, 0, ENEMY_TYPE_GNEISS);

    enemy_spawn(1500, 80, ENEMY_TYPE_FERRIS);
    enemy_spawn(1600, 20, ENEMY_TYPE_GNEISS);
    enemy_spawn(1700, 30, ENEMY_TYPE_FERRIS);
    enemy_spawn(1900, 70, ENEMY_TYPE_GNEISS);

    enemy_spawn(2200, 80, ENEMY_TYPE_FERRIS);
    enemy_spawn(2500, 20, ENEMY_TYPE_GNEISS);
    enemy_spawn(2800, 30, ENEMY_TYPE_FERRIS);
    enemy_spawn(3100, 70, ENEMY_TYPE_GNEISS);

    enemy_spawn(3550, 0, ENEMY_TYPE_GNEISS);

    enemy_spawn(3800, 80, ENEMY_TYPE_FERRIS);
    enemy_spawn(3900, 20, ENEMY_TYPE_GNEISS);
    enemy_spawn(4300, 30, ENEMY_TYPE_FERRIS);
    enemy_spawn(4700, 70, ENEMY_TYPE_GNEISS);

    enemy_spawn(5200, 20, ENEMY_TYPE_GNEISS);
    enemy_spawn(5300, -50, ENEMY_TYPE_FERRIS);

    enemy_spawn(6500, -20, ENEMY_TYPE_GNEISS);
    enemy_spawn(7000, 30, ENEMY_TYPE_FERRIS);

    enemy_spawn(8500, 40, ENEMY_TYPE_BUTCHER);
}

void game_cleanup_enemies() {
    for (int i = 0; i < game->enemy_count; i++) {
        struct enemy_t *enemy = &game->enemies[i];
        enemy_cleanup(enemy);
    }

    free(game->enemies);
    game->enemies     = NULL;
    game->enemy_count = 0;
}

void game_cleanup_resources() {
    if (game->fx_punch.sprite) {
        sprite_delete(game->fx_punch.sprite);
        game->fx_punch.sprite = NULL;
    }

    if (game->fx_blood.sprite) {
        sprite_delete(game->fx_blood.sprite);
        game->fx_blood.sprite = NULL;
    }

    if (game->level_fire) {
        sprite_delete(game->level_fire);
        game->level_fire = NULL;
    }

    if (game->bmp_avatar_player) {
        SDL_DestroyTexture(game->bmp_avatar_player);
        game->bmp_avatar_player = NULL;
    }

    if (game->bmp_bg) {
        SDL_DestroyTexture(game->bmp_bg);
        game->bmp_bg = NULL;
    }

    if (game->bmp_bg_far) {
        SDL_DestroyTexture(game->bmp_bg_far);
        game->bmp_bg_far = NULL;
    }

    for (int i = 0; i < 10; i++) {
        if (game->bmp_level_layers[i]) {
            SDL_DestroyTexture(game->bmp_level_layers[i]);
            game->bmp_level_layers[i] = NULL;
        }
    }

    if (game->bmp_text) {
        SDL_DestroyTexture(game->bmp_text);
        game->bmp_text = NULL;
    }

    if (game->font) {
        font_delete(game->font);
        game->font = NULL;
    }

    if (game->font_big) {
        font_delete(game->font_big);
        game->font_big = NULL;
    }
}

void game_delete() {
    if (!game) {
        return;
    }

    game_cleanup_enemies();

    if (game->player) {
        player_delete(game->player);
        game->player = NULL;
    }

    free(game->draw_list);
    game->draw_list = NULL;

    game_cleanup_resources();

    if (game->renderer) {
        SDL_DestroyRenderer(game->renderer);
        game->renderer = NULL;
    }

    if (game->window) {
        SDL_DestroyWindow(game->window);
        game->window = NULL;
    }

    free(game);
    game = NULL;

    TTF_Quit();
    SDL_Quit();
}

static void game_draw_text(HDC hdc, HFONT font, const wchar_t *text, float x, float y, COLORREF color) {
    if (!hdc || !font || !font->ttf || !text || !text[0]) {
        return;
    }

    char *utf8 = utf8_alloc_from_wide(text);
    if (!utf8) {
        return;
    }

    Uint8 r;
    Uint8 g;
    Uint8 b;
    colorref_to_rgb(color, &r, &g, &b);

    SDL_Color fg;
    fg.r = r;
    fg.g = g;
    fg.b = b;
    fg.a = 255;

    size_t len           = SDL_strlen(utf8);
    SDL_Surface *surface = TTF_RenderText_Blended(font->ttf, utf8, len, fg);
    if (!surface) {
        utf8_free(utf8);
        return;
    }

    SDL_Texture *texture = SDL_CreateTextureFromSurface(hdc, surface);
    if (texture) {
        SDL_FRect dst;
        dst.x = x;
        dst.y = y;
        dst.w = (float)surface->w;
        dst.h = (float)surface->h;
        (void)SDL_RenderTexture(hdc, texture, NULL, &dst);
        SDL_DestroyTexture(texture);
    }

    SDL_DestroySurface(surface);
    utf8_free(utf8);
}

static void game_draw_text_centered(HDC hdc, HFONT font, const wchar_t *text, RECT *rect, COLORREF color) {
    if (!hdc || !font || !font->ttf || !text || !text[0] || !rect) {
        return;
    }

    char *utf8 = utf8_alloc_from_wide(text);
    if (!utf8) {
        return;
    }

    Uint8 r;
    Uint8 g;
    Uint8 b;
    colorref_to_rgb(color, &r, &g, &b);

    SDL_Color fg;
    fg.r = r;
    fg.g = g;
    fg.b = b;
    fg.a = 255;

    size_t len           = SDL_strlen(utf8);
    SDL_Surface *surface = TTF_RenderText_Blended(font->ttf, utf8, len, fg);
    if (!surface) {
        utf8_free(utf8);
        return;
    }

    SDL_Texture *texture = SDL_CreateTextureFromSurface(hdc, surface);
    if (texture) {
        int rw = rect->right - rect->left;
        int rh = rect->bottom - rect->top;

        SDL_FRect dst;
        dst.x = (float)rect->left + ((float)(rw - surface->w) / 2.0f);
        dst.y = (float)rect->top + ((float)(rh - surface->h) / 2.0f);
        dst.w = (float)surface->w;
        dst.h = (float)surface->h;

        (void)SDL_RenderTexture(hdc, texture, NULL, &dst);
        SDL_DestroyTexture(texture);
    }

    SDL_DestroySurface(surface);
    utf8_free(utf8);
}

void game_draw_avatar(HDC hdc, int x, int y) { graphics_draw_surface(hdc, game->bmp_avatar_player, x, y, 48, 48, 0, 0, 24, 24, 0, 0); }

void game_draw_player_stat(HDC hdc, int x) {
    wchar_t str_score[256];

    game_draw_avatar(hdc, x, 5);

    game_draw_text(hdc, game->font, L"JACK", (float)(x + 60), 20.0f, RGB(255, 255, 255));

    swprintf(str_score, 256, L"%05d", game->player->score);
    game_draw_text(hdc, game->font, str_score, (float)(x + 200), 20.0f, RGB(255, 255, 0));

    graphics_draw_lifebar(hdc, x, 60, 20, 300, game->player->base.health);
}

static float level_stretch = 0.4f;
static float org_width     = 3664;

void game_draw_level(HDC hdc, RECT *rect) {
    float level_scaled = (1.0f / level_stretch);
    game->max_view_x   = (org_width * level_scaled - rect->right);

    float stretched_width = (float)rect->right * level_stretch;
    game->rect_width      = (float)rect->right;

    graphics_draw_surface(hdc, game->bmp_bg_far, 0, 0, rect->right, (int)(rect->bottom * 0.7f), (int)(game->view_x_far * (level_stretch - 0.3f)), 0,
                          (int)stretched_width, 144, 0, 0);

    graphics_draw_surface(hdc, game->bmp_bg, 0, 0, rect->right, rect->bottom, (int)(game->view_x * level_stretch), 0, (int)stretched_width, 224, 0,
                          0);
}

void game_draw_level_layers(HDC hdc, RECT *rect) {
    float stretched_width = (float)rect->right * level_stretch;

    graphics_draw_surface(hdc, game->bmp_level_layers[0], 0, 0, rect->right, rect->bottom, (int)(game->view_x * level_stretch), 0,
                          (int)stretched_width, 224, 0, 0);
}

void effect_draw(struct effect_t *fx, HDC hdc) {
    if (fx->draw_punch) {
        sprite_draw(fx->sprite, &fx->pos, CHARACTER_DIRECTION_RIGHT, hdc);
    }
}

void sprite_draw_2(struct sprite_t *sprite, struct draw_t *draw);

void game_draw_level_fire(HDC hdc, RECT *rect) {
    float level_scaled = 1.0f / level_stretch;

    struct draw_t tdraw;
    struct draw_t *draw = &tdraw;
    sprite_draw_2(game->level_fire, draw);

    float scaled_width = draw->width * level_scaled;
    float gap          = rect->right - scaled_width;

    graphics_draw_surface(hdc, draw->hbitmap, (int)((-game->view_x) + game->max_view_x + gap), 0, (int)scaled_width, rect->bottom, draw->src_x,
                          draw->src_y, draw->src_width, draw->src_height, draw->flip, draw->color_mask);
}

void game_draw(HDC hdc, RECT *rect) {
    const int state = game->state;

    graphics_clear();

    SDL_SetRenderDrawColor(hdc, 127, 184, 145, 255);
    (void)SDL_RenderClear(hdc);

    RECT rcText = *rect;

    if (state == GAME_STATE_MENU) {
        game_draw_level(hdc, rect);
        if (game->time_text_blink < 50) {
            game_draw_text_centered(hdc, game->font, L"Press Enter to Play", &rcText, RGB(255, 255, 0));
        }
    } else if (state == GAME_STATE_PLAYING || state == GAME_STATE_PAUSED || state == GAME_STATE_OVER || state == GAME_STATE_INTRO ||
               state == GAME_STATE_CUTSCENE || state == GAME_STATE_WIN) {
        game_draw_level(hdc, rect);
        game_draw_level_fire(hdc, rect);

        for (int i = 0; i < game->enemy_count; i++) {
            struct enemy_t *enemy = &game->enemies[i];
            enemy_draw(enemy, hdc);
        }

        player_draw(game->player, hdc);

        effect_draw(&game->fx_punch, hdc);
        effect_draw(&game->fx_blood, hdc);

        graphics_swap_buffer(hdc, rect);

        for (int i = 0; i < game->enemy_count; i++) {
            struct enemy_t *enemy  = &game->enemies[i];
            struct character_t *ch = &enemy->base;
            if (ch->health > 0 && (enemy->engaging == 1 || ch->state == CHARACTER_STATE_HIT)) {
                struct vector3d_t center;
                character_get_center(ch, &center);

                int width  = 70;
                int height = 8;
                float x    = (-game->view_x) + center.x - (width / 2.0f);
                float y    = ch->position.y + ch->position.z - (ch->sprite->height * ch->sprite->scale);

                graphics_draw_lifebar(hdc, (int)x, (int)y, height, width, ch->health);
            }
        }

        if (game->fx_smack_time > 0) {
            float width  = 130.0f * 1.2f;
            float height = 107.0f * 1.2f;

            float x = ((-game->view_x) + game->fx_smack_x) - (width / 2.0f);
            float y = game->fx_smack_y - (height / 2.0f);

            graphics_draw_surface(hdc, game->bmp_text, (int)x, (int)y, (int)width, (int)height, 0, 0, 130, 107, 0, RGB(0, 0, 248));
        }

        game_draw_level_layers(hdc, rect);

        game_draw_player_stat(hdc, 10);

        if (state == GAME_STATE_PAUSED) {
            if (game->time_text_blink < 50) {
                game_draw_text_centered(hdc, game->font, L"Press Enter to Resume", &rcText, RGB(255, 255, 0));
            }

            RECT pausedRect = rcText;
            pausedRect.top -= 50;
            pausedRect.bottom -= 50;
            game_draw_text_centered(hdc, game->font_big, L"PAUSED", &pausedRect, RGB(255, 255, 0));
        } else if (state == GAME_STATE_CUTSCENE) {
            if (game->time_text_blink < 70) {
                game_draw_text_centered(hdc, game->font_big, L"BOSS APPROACHING!", &rcText, RGB(255, 255, 0));

                RECT cutsceneText = rcText;
                cutsceneText.top += 90;
                cutsceneText.bottom += 90;
                game_draw_text_centered(hdc, game->font, L"Get Ready...", &cutsceneText, RGB(255, 255, 0));
            }
        } else if (state == GAME_STATE_WIN) {
            if (game->time_text_blink < 50) {
                game_draw_text_centered(hdc, game->font_big, L"YOU WIN!!!", &rcText, RGB(255, 255, 0));

                RECT restartText = rcText;
                restartText.top += 90;
                restartText.bottom += 90;
                game_draw_text_centered(hdc, game->font, L"Press Enter to Play Again", &restartText, RGB(255, 255, 0));
            }
        } else if (state == GAME_STATE_OVER) {
            if (game->time_text_blink < 50) {
                game_draw_text_centered(hdc, game->font_big, L"YOU DIED", &rcText, RGB(255, 255, 0));

                RECT restartText = rcText;
                restartText.top += 90;
                restartText.bottom += 90;
                game_draw_text_centered(hdc, game->font, L"Press Enter to Retry", &restartText, RGB(255, 255, 0));
            }
        } else if (state == GAME_STATE_INTRO) {
            if (game->intro_time > 200) {
                game_draw_text_centered(hdc, game->font_big, L"READY?", &rcText, RGB(255, 255, 0));
            } else if (game->intro_time > 100) {
                game_draw_text_centered(hdc, game->font_big, L"STEADY??", &rcText, RGB(255, 255, 0));
            } else if (game->time_text_blink < 50) {
                game_draw_text_centered(hdc, game->font_big, L"GO FIGHT!!!", &rcText, RGB(255, 255, 0));
            }
        }
    }

    (void)SDL_RenderPresent(hdc);
}

static void game_draw_debug(HDC hdc) {
    for (int i = 0; i < game->enemy_count; i++) {
        struct enemy_t *enemy  = &game->enemies[i];
        struct character_t *ch = &enemy->base;
        for (int j = 0; j < ch->hit_box_count; j++) {
            RECT *box = &ch->hit_boxes[j];
            graphics_draw_rect(hdc, box, RGB(255, 0, 0));
        }
    }

    for (int i = 0; i < game->player->base.hit_box_count; i++) {
        RECT *box = &game->player->base.hit_boxes[i];
        graphics_draw_rect(hdc, box, RGB(0, 255, 0));
    }
}

void enemy_remove(int index) {
    int count = game->enemy_count - 1;
    for (int i = index; i < count; i++) {
        game->enemies[i] = game->enemies[i + 1];
    }
    game->enemy_count--;
}

void effect_update(struct effect_t *fx, float dt) {
    sprite_update(fx->sprite, dt);

    struct animation_t *anim = fx->anim;
    if (anim->animation_ended) {
        fx->draw_punch = 0;
    }
}

void game_update_enemies(float dt) {
    int idx_remove = -1;

    for (int i = 0; i < game->enemy_count; i++) {
        struct enemy_t *enemy = &game->enemies[i];
        if (enemy->marked_for_delete) {
            idx_remove = i;
        } else {
            enemy_update(enemy, i, dt);
        }
    }
    if (idx_remove != -1) {
        enemy_remove(idx_remove);
    }
}

void game_trigger_spawn_enemies(float dt) {
    (void)dt;

    float x = game->player->base.position.x;
    struct enemy_t *e;
    if (game->spawn_trigger == 0) {
        if (x > 1000) {
            game->spawn_trigger++;

            e             = enemy_spawn(game->view_x - 100, -50, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;

            e             = enemy_spawn(game->view_x - 200, 0, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;
        }
    } else if (game->spawn_trigger == 1) {
        if (x > 2000) {
            game->spawn_trigger++;

            e             = enemy_spawn(game->view_x + game->rect_width, 0, ENEMY_TYPE_GNEISS);
            e->base.state = CHARACTER_STATE_RUNNING;

            e             = enemy_spawn(game->view_x - 100, 50, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;
        }
    } else if (game->spawn_trigger == 2) {
        if (x > 4000) {
            game->spawn_trigger++;

            e             = enemy_spawn(game->view_x + game->rect_width, 0, ENEMY_TYPE_GNEISS);
            e->base.state = CHARACTER_STATE_RUNNING;

            e             = enemy_spawn(game->view_x - 100, 50, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;
        }
    } else if (game->spawn_trigger == 3) {
        if (x > 5000) {
            game->spawn_trigger++;

            e             = enemy_spawn(game->view_x + game->rect_width, 50, ENEMY_TYPE_GNEISS);
            e->base.state = CHARACTER_STATE_RUNNING;

            e             = enemy_spawn(game->view_x - 100, -50, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;
        }
    } else if (game->spawn_trigger == 4) {
        if (x > 6000) {
            game->spawn_trigger++;

            e             = enemy_spawn(game->view_x + game->rect_width, 50, ENEMY_TYPE_GNEISS);
            e->base.state = CHARACTER_STATE_RUNNING;

            e             = enemy_spawn(game->view_x - 100, -50, ENEMY_TYPE_GNEISS);
            e->base.state = CHARACTER_STATE_RUNNING;
        }
    } else if (game->spawn_trigger == 5) {
        if (x > 7000) {
            game->spawn_trigger++;

            e             = enemy_spawn(game->view_x - 100, -50, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;

            e             = enemy_spawn(game->view_x - 200, 0, ENEMY_TYPE_FERRIS);
            e->base.state = CHARACTER_STATE_RUNNING;
        }
    }
}

void game_update(float dt) {
    const int state = game->state;

    if (state == GAME_STATE_PLAYING) {
        sprite_update(game->level_fire, dt);
        player_update(game->player, dt);
        game_update_enemies(dt);

        if (game->state != GAME_STATE_PLAYING) {
            return;
        }

        effect_update(&game->fx_punch, dt);
        effect_update(&game->fx_blood, dt);

        if (game->fx_smack_time > 0) {
            game->fx_smack_time -= dt;
        }

        game_trigger_spawn_enemies(dt);
    } else if (state == GAME_STATE_INTRO || state == GAME_STATE_CUTSCENE) {
        if (game->time_text_blink > 100) {
            game->time_text_blink = 0;
        }
        game->time_text_blink += dt * 3.5f;
    } else {
        if (game->time_text_blink > 100) {
            game->time_text_blink = 0;
        }
        game->time_text_blink += dt;
    }

    if (state == GAME_STATE_WIN) {
        sprite_update(game->level_fire, dt);
        player_update(game->player, dt);
    } else if (state == GAME_STATE_CUTSCENE) {
        sprite_update(game->level_fire, dt);

        if (game->cutscene_time > 0) {
            game->cutscene_time -= dt;
        } else {
            game->cutscene_time = 0;
            game->state         = GAME_STATE_PLAYING;
            game_begin_boss_intro();
        }
    } else if (state == GAME_STATE_INTRO) {
        player_update(game->player, dt);
        game_update_enemies(dt);

        if (game->intro_time > 0) {
            game->intro_time -= dt;
        } else {
            game->state = GAME_STATE_PLAYING;
        }
    } else if (state == GAME_STATE_MENU) {
        game->view_x += 1.1f * dt;
        game->view_x_far = game->view_x * 0.6f;

        if (game->view_x >= game->max_view_x) {
            game->view_x = 0;
        }
    }
}

void game_exit() { game->running = 0; }

void game_check_input() {
    if (game->state == GAME_STATE_PLAYING) {
        if (game->keyboard_state[VK_LEFT]) {
            if (game->player->base.health > 0) {
                game->player->base.velocity.x = -game->player->movement_speed;
                if (game->player->base.on_ground) {
                    player_set_state(game->player, CHARACTER_STATE_WALKING);
                }
            }
        } else if (game->keyboard_state[VK_RIGHT]) {
            if (game->player->base.health > 0) {
                game->player->base.velocity.x = game->player->movement_speed;
                if (game->player->base.on_ground) {
                    player_set_state(game->player, CHARACTER_STATE_WALKING);
                }
            }
        } else {
            game->player->base.velocity.x = 0;
        }

        if (game->keyboard_state[VK_UP]) {
            if (game->player->base.health > 0) {
                game->player->base.velocity.z = -game->player->movement_speed;
                if (game->player->base.on_ground) {
                    player_set_state(game->player, CHARACTER_STATE_WALKING);
                }
            }
        } else if (game->keyboard_state[VK_DOWN]) {
            if (game->player->base.health > 0) {
                game->player->base.velocity.z = game->player->movement_speed;
                if (game->player->base.on_ground) {
                    player_set_state(game->player, CHARACTER_STATE_WALKING);
                }
            }
        } else {
            game->player->base.velocity.z = 0;
        }
    }
}

void game_input(int key, int down) {
    if (key < 0 || key >= SDL_SCANCODE_COUNT) {
        return;
    }

    if (key == VK_ESCAPE && down) {
        game_exit();
    }

    if (down) {
        game->keyboard_state[key] = 1;

        if (key == VK_RETURN) {
            if (game->state == GAME_STATE_MENU) {
                game_start_new();
            } else if (game->state == GAME_STATE_PLAYING) {
                game->state = GAME_STATE_PAUSED;
            } else if (game->state == GAME_STATE_PAUSED) {
                game->state = GAME_STATE_PLAYING;
            } else if (game->state == GAME_STATE_CUTSCENE) {
                game->cutscene_time = 0;
                game->state         = GAME_STATE_PLAYING;
                game_begin_boss_intro();
            } else if (game->state == GAME_STATE_OVER || game->state == GAME_STATE_WIN) {
                game_start_new();
            }
        }

        if (game->state == GAME_STATE_PLAYING && game->player->base.health > 0) {
            if (key == VK_SPACE && player_can_attack == 1) {
                player_set_state(game->player, CHARACTER_STATE_FIGHT);
                player_can_attack = 0;
            }

            if (key == VK_CONTROL || key == SDL_SCANCODE_RCTRL) {
                player_set_state(game->player, CHARACTER_STATE_JUMP);
            }
        }
    } else {
        if (game->state == GAME_STATE_PLAYING && game->player->base.health > 0) {
            switch (key) {
            case VK_LEFT:
            case VK_RIGHT:
            case VK_UP:
            case VK_DOWN:
                player_set_state(game->player, CHARACTER_STATE_IDLE);
                break;
            case VK_SPACE:
                player_can_attack = 1;
                break;
            default:
                break;
            }
        }

        game->keyboard_state[key] = 0;
    }
}

static void game_handle_event(const SDL_Event *event) {
    switch (event->type) {
    case SDL_EVENT_QUIT:
        game_exit();
        break;

    case SDL_EVENT_KEY_DOWN:
        if (!event->key.repeat) {
            game_input((int)event->key.scancode, 1);

            if (event->key.scancode == SDL_SCANCODE_KP_ENTER) {
                game_input(VK_RETURN, 1);
            }
        }
        break;

    case SDL_EVENT_KEY_UP:
        game_input((int)event->key.scancode, 0);

        if (event->key.scancode == SDL_SCANCODE_KP_ENTER) {
            game_input(VK_RETURN, 0);
        }
        break;

    case SDL_EVENT_WINDOW_RESIZED:
        game->width  = event->window.data1;
        game->height = event->window.data2;
        break;

    default:
        break;
    }
}

void game_run() {
    Uint64 start_counter = SDL_GetPerformanceCounter();
    Uint64 frequency     = SDL_GetPerformanceFrequency();

    while (game->running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            game_handle_event(&event);
        }

        Uint64 end_counter = SDL_GetPerformanceCounter();

        double seconds_per_frame = (((double)(end_counter - start_counter) * 100.0f) / (double)frequency);
        start_counter            = end_counter;

        game_check_input();
        game_update((float)seconds_per_frame);

        int output_w = game->width;
        int output_h = game->height;
        (void)SDL_GetRenderOutputSize(game->renderer, &output_w, &output_h);

        RECT viewport;
        viewport.left   = 0;
        viewport.top    = 0;
        viewport.right  = output_w;
        viewport.bottom = output_h;

        game_draw(game->renderer, &viewport);
    }
}

static void game_reset_player() {
    struct player_t *player       = game->player;
    struct character_t *character = &player->base;

    character->health     = 100.0f;
    character->visible    = 1;
    character->on_ground  = 1;
    character->direction  = CHARACTER_DIRECTION_RIGHT;
    character->prev_state = 0;
    character->state      = 0;

    vector3d_zero(&character->position);
    vector3d_zero(&character->velocity);

    character->position.x = 350;
    character->position.y = game->ground_y;

    player->score            = 0;
    player->hit_reset        = 0;
    player->hit_streak       = 0;
    player->hit_recover_time = 0;

    player_set_state(player, CHARACTER_STATE_IDLE);
    player_calculate_hit_boxes(player);
}

int main() {
    if (game_init()) {
        game_run();
        game_delete();
    }
    return 0;
}
