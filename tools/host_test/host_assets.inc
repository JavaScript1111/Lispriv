/* host-test asset manager: filesystem-backed AAssetManager for the
 * standalone audio tests (tools/test_eclipse_*.c), which run the real audio
 * engine on a desktop against the repository asset tree. Test-only; the
 * shipped game gets its assets from Android (AAssetManager) instead.
 * Include before src/engine/audio/decode_mixer.inc, after the ds_log stubs. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
/* types/prototypes come from the host-test Android stub (same include the
 * real engine uses); this file only supplies the definitions. */
#include <android/asset_manager.h>

struct AAssetManager {
    int unused;
};

struct AAsset {
    uint8_t *data;
    size_t len;
    size_t pos;
};

static char host_asset_root[512] = "assets";
static struct AAssetManager host_amgr_singleton = {0};

static void host_assets_set_root(const char *dir) {
    if (!dir || !*dir)
        return;
    snprintf(host_asset_root, sizeof(host_asset_root), "%s", dir);
}

static struct AAssetManager *host_asset_manager(void) { return &host_amgr_singleton; }

AAsset *AAssetManager_open(struct AAssetManager *mgr, const char *filename, int mode) {
    static const char *const prefixes[] = {"", "sounds/tracks/", "sounds/sfx/", "audio/tracks/",
                                           "audio/sfx/", "textures/"};
    size_t i;
    (void)mgr;
    (void)mode;
    if (!filename || !*filename)
        return NULL;
    for (i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++) {
        char path[1024];
        FILE *f;
        long sz;
        size_t got;
        AAsset *a;
        if (prefixes[i][0] && strchr(filename, '/'))
            continue; /* bare-name fallbacks only */
        snprintf(path, sizeof(path), "%s/%s%s", host_asset_root, prefixes[i], filename);
        f = fopen(path, "rb");
        if (!f)
            continue;
        if (fseek(f, 0, SEEK_END) != 0) {
            fclose(f);
            return NULL;
        }
        sz = ftell(f);
        rewind(f);
        a = (AAsset *)calloc(1, sizeof(AAsset));
        if (!a) {
            fclose(f);
            return NULL;
        }
        a->data = (uint8_t *)malloc((size_t)sz > 0 ? (size_t)sz : 1);
        if (!a->data) {
            free(a);
            fclose(f);
            return NULL;
        }
        got = fread(a->data, 1, (size_t)sz, f);
        fclose(f);
        if (got != (size_t)sz) {
            free(a->data);
            free(a);
            return NULL;
        }
        a->len = (size_t)sz;
        a->pos = 0;
        return a;
    }
    return NULL;
}

off_t AAsset_getLength(AAsset *asset) { return asset ? (off_t)asset->len : 0; }

int AAsset_read(AAsset *asset, void *buf, size_t count) {
    size_t left, n;
    if (!asset || !buf)
        return -1;
    left = asset->len - asset->pos;
    n = count < left ? count : left;
    if (n == 0)
        return 0;
    memcpy(buf, asset->data + asset->pos, n);
    asset->pos += n;
    return (int)n;
}

int AAsset_close(AAsset *asset) {
    if (!asset)
        return -1;
    free(asset->data);
    free(asset);
    return 0;
}
