/* HorrorTok: vertical-only shell (the former Cubic Battle game code was
 * removed entirely). Two screens only:
 *   - login: nick + password fields; one button creates the account on
 *     first use and signs in afterwards (users/<nick> in the horror-game1
 *     Realtime Database, whose rules allow everyone -- see network.h).
 *   - feed: a TikTok-style vertical placeholder shown after login.
 * All drawing goes through the shared engine (src/engine), which the
 * Android platform layer drives via game_init/game_update/game_draw/
 * game_touch/game_back/game_reset/game_bye below. */
#include "game/game.h"
#include "engine/runtime.h"
#include "engine/network.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define COL_BG 0xFF121016u
#define COL_PANEL 0xFF211D2Bu
#define COL_PANEL_DARK 0xFF1A1721u
#define COL_ACCENT 0xFFFE2C55u
#define COL_CYAN 0xFF25F4EEu
#define COL_TEXT 0xFFFFFFFFu
#define COL_DIM 0xFFA39FB2u
#define COL_ERROR 0xFFFF6B81u
#define COL_OK 0xFF7DFFB2u

enum { SCREEN_LOGIN = 0, SCREEN_FEED = 1 };

static int screen;
static char nick_buf[32];
static char pass_buf[64];
static int field; /* 0 none, 1 nick, 2 password */
static char status_text[160];
static int status_is_error;

/* net_auth runs on a worker thread: the http round-trips must never block
 * the drawing/input thread. */
static volatile int auth_state; /* 0 idle, 1 running, 2 done */
static double auth_code;
static char auth_nick[32];
static char auth_pass[64];

static void *auth_thread(void *unused) {
    (void)unused;
    auth_code = net_auth(NET_FIREBASE_URL, auth_nick, auth_pass);
    auth_state = 2;
    return NULL;
}

static void auth_start(void) {
    pthread_t thread;
    snprintf(auth_nick, sizeof(auth_nick), "%s", nick_buf);
    snprintf(auth_pass, sizeof(auth_pass), "%s", pass_buf);
    snprintf(status_text, sizeof(status_text), "Подключение к базе…");
    status_is_error = 0;
    auth_code = 0;
    auth_state = 1;
    if (pthread_create(&thread, NULL, auth_thread, NULL) == 0)
        pthread_detach(thread);
    else {
        auth_state = 2;
        auth_code = NET_ERROR;
    }
}

static void auth_apply(void) {
    auth_state = 0;
    if (auth_code == NET_LOGIN_OK) {
        snprintf(status_text, sizeof(status_text), "Готово: вы вошли как %s", auth_nick);
        status_is_error = 0;
        screen = SCREEN_FEED;
        net_connect(NET_FIREBASE_URL, NET_DEFAULT_ROOM);
        return;
    }
    if (auth_code == NET_LOGIN_WRONG_PASS)
        snprintf(status_text, sizeof(status_text), "Неверный пароль для этого ника");
    else if (auth_code == NET_LOGIN_BAD_NICK)
        snprintf(status_text, sizeof(status_text), "Ник: 1–16 символов (буквы, цифры, _)");
    else if (auth_code == NET_LOGIN_BAD_PASS)
        snprintf(status_text, sizeof(status_text), "Пароль: от 1 до 32 символов");
    else
        snprintf(status_text, sizeof(status_text), "Ошибка сети. Проверьте интернет и попробуйте ещё раз");
    status_is_error = 1;
}

static void field_sync(void) {
    if (field == 1)
        keyboard_get_text_to(nick_buf, sizeof(nick_buf));
    else if (field == 2)
        keyboard_get_text_to(pass_buf, sizeof(pass_buf));
}

static void field_focus(int which) {
    field_sync();
    field = which;
    keyboard_clear();
    keyboard_type(which == 1 ? nick_buf : pass_buf);
    keyboard_show();
}

/* ---------- layout (recomputed from screen_w/screen_h every call) ---------- */

typedef struct {
    float x, w, margin;
    float nick_y, pass_y, btn_y, field_h, btn_h;
    float logout_x, logout_y, logout_w, logout_h;
} Layout;

static Layout make_layout(void) {
    Layout l;
    float w = screen_w > 0 ? (float)screen_w : 1080.0f;
    float h = screen_h > 0 ? (float)screen_h : 1920.0f;
    l.margin = w * 0.07f;
    l.w = w - l.margin * 2.0f;
    if (l.w > 520.0f)
        l.w = 520.0f;
    l.x = (w - l.w) * 0.5f;
    l.field_h = h * 0.062f;
    if (l.field_h < 48.0f)
        l.field_h = 48.0f;
    l.btn_h = l.field_h * 1.1f;
    l.nick_y = h * 0.34f;
    l.pass_y = l.nick_y + l.field_h + h * 0.022f;
    l.btn_y = l.pass_y + l.field_h + h * 0.03f;
    l.logout_w = w * 0.22f;
    l.logout_h = l.field_h * 0.8f;
    l.logout_x = w - l.margin - l.logout_w;
    l.logout_y = h * 0.035f;
    return l;
}

static int hit(float x, float y, float rx, float ry, float rw, float rh) {
    return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
}

static void draw_centered(const char *text, float cx, float y, float scale, uint32_t color) {
    float tw = (float)text_ink_width(text) * scale;
    text_scaled(text, cx - tw * 0.5f, y, color, scale);
}

/* ---------- login screen ---------- */

static void draw_field(const Layout *l, float y, const char *value, const char *hint, int masked, int focused) {
    size_t i;
    char dots[64];
    const char *shown = value;
    if (masked) {
        size_t n = strlen(value);
        if (n >= sizeof(dots))
            n = sizeof(dots) - 1;
        for (i = 0; i < n; i++)
            dots[i] = '*';
        dots[n] = '\0';
        shown = dots;
    }
    cb_button_gradient(l->x, y, l->w, l->field_h, 14.0f, focused ? 0xFF35304A : COL_PANEL);
    if (!shown[0])
        text_scaled(hint, l->x + 18.0f, y + l->field_h * 0.32f, COL_DIM, 0.62f);
    else
        text_scaled(shown, l->x + 18.0f, y + l->field_h * 0.32f, COL_TEXT, 0.62f);
    if (focused && keyboard_visible())
        rect(l->x + 14.0f + (float)text_ink_width(shown[0] ? shown : hint) * 0.62f, y + l->field_h * 0.22f, 3.0f,
             l->field_h * 0.56f, COL_CYAN);
}

static void draw_login(void) {
    Layout l = make_layout();
    float w = (float)screen_w, h = (float)screen_h;
    float scale = l.w / 520.0f;
    if (scale < 0.55f)
        scale = 0.55f;

    rect(0, 0, w, h, COL_BG);
    draw_centered("HorrorTok", w * 0.5f, h * 0.13f, 1.7f * scale, COL_TEXT);
    draw_centered("вертикальная лента • аккаунт", w * 0.5f, h * 0.13f + 64.0f * scale, 0.62f * scale, COL_DIM);

    text_scaled("Ник", l.x, l.nick_y - l.field_h * 0.55f, COL_DIM, 0.55f * scale);
    draw_field(&l, l.nick_y, nick_buf, "например: horror_fan", 0, field == 1);
    text_scaled("Пароль", l.x, l.pass_y - l.field_h * 0.55f, COL_DIM, 0.55f * scale);
    draw_field(&l, l.pass_y, pass_buf, "пароль аккаунта", 1, field == 2);

    cb_button_gradient(l.x, l.btn_y, l.w, l.btn_h, 16.0f,
                       auth_state == 1 ? 0xFF8A8496u : COL_ACCENT);
    draw_centered(auth_state == 1 ? "Подключение…" : "Создать аккаунт / Войти", w * 0.5f,
                  l.btn_y + l.btn_h * 0.3f, 0.68f * scale, COL_TEXT);

    if (status_text[0])
        draw_centered(status_text, w * 0.5f, l.btn_y + l.btn_h + h * 0.03f, 0.55f * scale,
                      status_is_error ? COL_ERROR : COL_OK);
    draw_centered("Аккаунт создастся в базе horror-game1 при первом входе", w * 0.5f, h * 0.9f, 0.5f * scale,
                  COL_DIM);
}

/* ---------- feed screen (TikTok-style placeholder, no game content) ---------- */

static void draw_feed(void) {
    Layout l = make_layout();
    float w = (float)screen_w, h = (float)screen_h;
    float scale = l.w / 520.0f;
    float vid_x = l.margin * 0.55f, vid_y = h * 0.09f, vid_w = w - vid_x * 2.0f, vid_h = h * 0.74f;
    float rail_x = w - vid_x - 30.0f * scale - 34.0f * scale;
    float rail_ys[3];
    const char *rail_labels[3] = {"Нравится", "Коммент", "Поделиться"};
    const char *rail_values[3] = {"12K", "340", "89"};
    int i;

    rect(0, 0, w, h, COL_BG);

    /* top tabs + logout */
    draw_centered("Подписка", w * 0.42f, h * 0.018f, 0.55f * scale, COL_DIM);
    draw_centered("Для вас", w * 0.62f, h * 0.018f, 0.62f * scale, COL_TEXT);
    rect(w * 0.56f, h * 0.018f + 30.0f * scale, w * 0.12f, 4.0f, COL_TEXT);
    cb_button_gradient(l.logout_x, l.logout_y + h * 0.035f, l.logout_w, l.logout_h, 12.0f, COL_PANEL);
    draw_centered("Выйти", l.logout_x + l.logout_w * 0.5f, l.logout_y + h * 0.035f + l.logout_h * 0.28f,
                  0.5f * scale, COL_TEXT);

    /* the "video" area: a tall gradient card with a play triangle */
    cb_button_gradient(vid_x, vid_y, vid_w, vid_h, 22.0f, 0xFF3B2D5Cu);
    {
        float cx = vid_x + vid_w * 0.5f, cy = vid_y + vid_h * 0.44f, r = vid_w * 0.16f;
        circle(cx, cy, r * 1.35f, 0x33FFFFFFu);
        line(cx - r * 0.55f, cy - r, cx - r * 0.55f, cy + r, r * 0.5f, COL_TEXT);
        line(cx - r * 0.55f, cy - r, cx + r * 0.85f, cy, r * 0.5f, COL_TEXT);
        line(cx - r * 0.55f, cy + r, cx + r * 0.85f, cy, r * 0.5f, COL_TEXT);
    }
    {
        char who[64];
        snprintf(who, sizeof(who), "@%s", auth_nick[0] ? auth_nick : nick_buf);
        text_scaled(who, vid_x + 18.0f * scale, vid_y + vid_h - 74.0f * scale, COL_TEXT, 0.62f * scale);
        text_scaled("Здесь скоро появится вертикальная лента видео", vid_x + 18.0f * scale,
                    vid_y + vid_h - 44.0f * scale, COL_DIM, 0.5f * scale);
    }

    /* right action rail */
    rail_ys[0] = vid_y + vid_h * 0.52f;
    rail_ys[1] = rail_ys[0] + h * 0.11f;
    rail_ys[2] = rail_ys[1] + h * 0.11f;
    for (i = 0; i < 3; i++) {
        float r = 27.0f * scale + 6.0f;
        circle(rail_x + r, rail_ys[i], r, COL_PANEL_DARK);
        draw_centered(rail_values[i], rail_x + r, rail_ys[i] - r * 0.32f, 0.5f * scale, COL_TEXT);
        draw_centered(rail_labels[i], rail_x + r, rail_ys[i] + r + 4.0f, 0.42f * scale, COL_DIM);
    }

    /* bottom navigation */
    rect(0, h * 0.915f, w, h * 0.085f, 0xFF0B0A10u);
    draw_centered("Главная", w * 0.22f, h * 0.94f, 0.52f * scale, COL_TEXT);
    cb_button_gradient(w * 0.44f, h * 0.925f, w * 0.12f, h * 0.057f, 10.0f, COL_ACCENT);
    draw_centered("+", w * 0.5f, h * 0.925f + h * 0.012f, 0.9f * scale, COL_TEXT);
    draw_centered("Профиль", w * 0.78f, h * 0.94f, 0.52f * scale, COL_DIM);
}

/* ---------- platform entry points ---------- */

void game_init(struct AAssetManager *assets) {
    (void)assets;
    screen = SCREEN_LOGIN;
    field = 0;
    auth_state = 0;
    nick_buf[0] = '\0';
    pass_buf[0] = '\0';
    status_text[0] = '\0';
    status_is_error = 0;
    net_set_firebase_key(NET_FIREBASE_KEY);
}

void game_update(void) {
    if (auth_state == 2)
        auth_apply();
    if (field && keyboard_visible())
        field_sync();
}

void game_draw(struct Buffer *buffer) {
    (void)buffer;
    if (screen_w <= 0 || screen_h <= 0)
        return;
    if (screen == SCREEN_FEED)
        draw_feed();
    else
        draw_login();
}

void game_touch(float x, float y, int action, int pointer_id) {
    Layout l;
    (void)pointer_id;
    if (action != 0) /* AMOTION_EVENT_ACTION_DOWN */
        return;
    l = make_layout();
    if (screen == SCREEN_FEED) {
        if (hit(x, y, l.logout_x, l.logout_y + (float)screen_h * 0.035f, l.logout_w, l.logout_h)) {
            net_logout();
            if (keyboard_visible())
                keyboard_hide();
            field = 0;
            screen = SCREEN_LOGIN;
            snprintf(status_text, sizeof(status_text), "Вы вышли из аккаунта");
            status_is_error = 0;
        }
        return;
    }
    if (hit(x, y, l.x, l.nick_y, l.w, l.field_h)) {
        field_focus(1);
        return;
    }
    if (hit(x, y, l.x, l.pass_y, l.w, l.field_h)) {
        field_focus(2);
        return;
    }
    if (hit(x, y, l.x, l.btn_y, l.w, l.btn_h) && auth_state == 0) {
        field_sync();
        field = 0;
        keyboard_hide();
        if (!nick_buf[0] || !pass_buf[0]) {
            snprintf(status_text, sizeof(status_text), "Введите ник и пароль");
            status_is_error = 1;
            return;
        }
        auth_start();
    }
}

int game_back(void) {
    if (keyboard_visible()) {
        keyboard_hide();
        field = 0;
        return 1;
    }
    if (screen == SCREEN_FEED) {
        net_logout();
        screen = SCREEN_LOGIN;
        return 1;
    }
    return 0;
}

void game_reset(void) {
    if (keyboard_visible())
        keyboard_hide();
    field = 0;
    auth_state = 0;
    nick_buf[0] = '\0';
    pass_buf[0] = '\0';
    status_text[0] = '\0';
    screen = SCREEN_LOGIN;
}

void game_bye(void) {
    if (keyboard_visible())
        keyboard_hide();
    if (screen == SCREEN_FEED)
        net_logout();
}
