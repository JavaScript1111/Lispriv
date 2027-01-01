/* real-audio test: load eclipse of two.wav through the host-test asset manager.
 * Build/run from the repo root:
 *   gcc -std=c99 -I. -Isrc -Itools/host_test/stub -o /tmp/test_eclipse_audio_load \
 *       tools/test_eclipse_audio_load.c third_party/monocypher.c -lm -lpthread
 *   /tmp/test_eclipse_audio_load assets */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* stubs for runtime.h externs used by the audio engine. */
int ds_log_quiet = 1;
void ds_log(const char *fmt, ...) { (void)fmt; }
void ds_log_err(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr); }

double dt = 1.0 / 60.0;
double tick_down(double v) { return v - dt; }
double clamp(double v, double lo, double hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }

/* host-test filesystem asset manager first (declares AAssetManager/AAsset
 * for the audio engine), then the real audio engine and crypto. */
#include "tools/host_test/host_assets.inc"
#include "src/engine/audio/decode_mixer.inc"
#include "src/engine/audio/playback.inc"
#include "src/engine/graphics/asset_crypto.inc"

/* ds_asset_unwrap is normally provided by asset_pack.inc; wire it to the
 * real crypto so encrypted packaged assets decrypt like the game does. */
int ds_asset_unwrap(const char *name, const uint8_t *input, size_t input_size,
                    uint8_t **plain_out, size_t *plain_size_out) {
    return cb4_asset_unwrap(name, input, input_size, plain_out, plain_size_out);
}

int main(int argc, char **argv) {
    const char *root = argc > 1 ? argv[1] : "assets";
    host_assets_set_root(root);

    /* initialize the asset manager pointer used by snd_open_candidate. */
    snd_amgr = host_asset_manager();

    const char *tracks[] = {
        "Eclipse Of Two.wav",
        "lobby.wav",
        "disco_01_roller_rink_sunset.wav",
    };
    int rc = 0;
    for (size_t i = 0; i < sizeof(tracks) / sizeof(tracks[0]); i++) {
        int ok = snd_load(tracks[i]);
        printf("snd_load('%s') = %d\n", tracks[i], ok);
        int looped = snd_loop(tracks[i]);
        printf("snd_loop('%s') = %d\n", tracks[i], looped);
        int playing = snd_playing(tracks[i]);
        printf("snd_playing('%s') = %d\n", tracks[i], playing);
        if (i == 0 && (ok != 1 || looped != 1 || playing != 1))
            rc = 1;
    }
    return rc;
}
