/* real-logic test: drive update_eclipse_music() through a simulated azum-vs-astra
 * combat using the real audio engine and the real battle_intro.inc logic.
 * stubs only render/ui/net/game-state so the music path is exercised verbatim.
 * Build/run from the repo root:
 *   gcc -std=c99 -I. -Isrc -Itools/host_test/stub -o /tmp/test_eclipse_music_real \
 *       tools/test_eclipse_music_real.c third_party/monocypher.c -lm -lpthread
 *   /tmp/test_eclipse_music_real assets */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

/* --- runtime.h externs used by the audio engine --- */
int ds_log_quiet = 1;
void ds_log(const char *fmt, ...) { (void)fmt; }
void ds_log_err(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr); }
double dt = 1.0 / 60.0;
double tick_down(double v) { return v - dt; }
double clamp(double v, double lo, double hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }
double fmin(double a, double b) { return a < b ? a : b; }

/* --- host-test asset manager, then the real audio engine + crypto --- */
#include "tools/host_test/host_assets.inc"
#include "src/engine/audio/decode_mixer.inc"
#include "src/engine/audio/playback.inc"
#include "src/engine/graphics/asset_crypto.inc"
int ds_asset_unwrap(const char *name, const uint8_t *input, size_t input_size,
                    uint8_t **plain_out, size_t *plain_size_out) {
    return cb4_asset_unwrap(name, input, input_size, plain_out, plain_size_out);
}

/* --- game-state globals / constants used by battle_intro.inc --- */
double player_class, enemy_class, game_state, t_dir, t_target;
double finished, event_mode, music_volume, max_players;
double boss_level, music_level, ambient_level;
const char *lobby_music_current = NULL;
const char *ambient_current = NULL;
#define CLASS_AZUM 1
#define CLASS_ASTRA 5
#define ST_SOLO 3
#define ST_ONLINE 4
#define ST_BOSS 6
#define WINTER_JINGLE "winter_jingle.wav"

double class_is_astra(double c) { return c == CLASS_ASTRA ? 1 : 0; }
double net_slot(void) { return -1; }
double net_player_online(double s) { (void)s; return 0; }
double net_player_class(double s) { (void)s; return 0; }
const char *boss_name_of(double l) { (void)l; return "Boss"; }

/* --- render/ui stubs (only referenced by draw/hold functions we do not call) --- */
int screen_w = 1280, screen_h = 720;
void drop_joy(void) {}
void player_vel_reset(void) {}
double quick_dash_t, quick_dash_boost_t, punch_lunge_left, blk_id, queued_punch, queued_super, player_block;
void rect(float x, float y, float w, float h, uint32_t c) { (void)x;(void)y;(void)w;(void)h;(void)c; }
void ctext_scaled(const char *s, double y, uint32_t c, double sc) { (void)s;(void)y;(void)c;(void)sc; }
void text_scaled(const char *s, float x, float y, uint32_t c, float sc) { (void)s;(void)x;(void)y;(void)c;(void)sc; }
double fit_text_scale(const char *s, double w, double sc) { (void)s;(void)w; return sc; }
int text_ink_width(const char *s) { (void)s; return 10; }
uint32_t ui_alpha_color(uint32_t c, double a) { (void)a; return c; }
uint32_t pack_c(uint32_t c) { return c; }
char *ds_num_to_string(double v) { (void)v; static char b[8]; snprintf(b, sizeof(b), "3"); return b; }

/* --- the real battle_intro logic --- */
#include "src/game/combat/battle_intro.inc"

int main(int argc, char **argv) {
    const char *root = argc > 1 ? argv[1] : "assets";
    host_assets_set_root(root);
    snd_amgr = host_asset_manager();

    /* simulate real startup: preload every sound the game loads before combat. */
    const char *preload[] = {
        "punch.wav", "dash.wav", "grab.wav", "gift.wav", "station.wav",
        "snowflake.wav", "snowball.wav", "ball.wav", "shield.wav", "strike.wav",
        "back_dash.wav", "reroll.wav", "cancel.wav", "overclock.wav",
        "zombie_punch.wav", "zombie_dash.wav", "azum_meme_dash.wav",
        "puppet_punch.wav", "puppet_strings.wav", "void_punch.wav", "void_reroll.wav",
        "button_click.wav", "lobby.wav", "calm.wav", "winter_lobby.wav",
        "ambient_lobby.wav", "ambient_winter.wav", "winter_jingle.wav",
        "disco_01_roller_rink_sunset.wav",
    };
    int loaded = 0;
    for (size_t i = 0; i < sizeof(preload) / sizeof(preload[0]); i++) {
        if (snd_load(preload[i]) == 1) loaded++;
    }
    printf("preloaded %d/%d sounds\n", loaded, (int)(sizeof(preload) / sizeof(preload[0])));

    /* simulate entering a solo azum-vs-astra fight, then a few seconds of combat. */
    music_volume = 50;
    game_state = ST_SOLO;
    t_dir = 0;              /* idle / in combat */
    t_target = ST_SOLO;
    finished = 0;
    event_mode = 0;
    player_class = CLASS_AZUM;
    enemy_class = CLASS_ASTRA;
    max_players = 4;

    printf("battle_intro_is_eclipse = %d\n", (int)battle_intro_is_eclipse());
    printf("eclipse_should_play    = %d\n", (int)eclipse_should_play());

    /* drive the music update for ~3 seconds (180 frames @ 60fps). */
    for (int i = 0; i < 180; i++) {
        update_eclipse_music();
    }

    int playing = snd_playing(ECLIPSE_OF_TWO_MUSIC);
    printf("after 3s: snd_playing('Eclipse Of Two.wav') = %d\n", playing);

    /* verify the mixer actually produces non-zero audio for the eclipse track. */
    int16_t mixbuf[256 * 2];
    int peak = 0;
    for (int i = 0; i < 40; i++) {
        snd_frame(mixbuf, 256);
        for (int s = 0; s < 256 * 2; s++) {
            int v = mixbuf[s] < 0 ? -mixbuf[s] : mixbuf[s];
            if (v > peak) peak = v;
        }
    }
    printf("snd_frame peak amplitude = %d\n", peak);

    int ok = snd_load(ECLIPSE_OF_TWO_MUSIC);
    printf("snd_load = %d\n", ok);

    if (playing == 1 && peak > 100) {
        printf("PASS: Eclipse Of Two is playing and produces audio\n");
        return 0;
    }
    printf("FAIL: Eclipse Of Two is NOT playing or silent (playing=%d peak=%d)\n", playing, peak);
    return 1;
}
