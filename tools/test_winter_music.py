#!/usr/bin/env python3
"""Winter menu music yields to boss fights and to higher-priority music."""
import os, subprocess, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
SOURCE = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w=1280; screen_h=720; state_create();
    stub_christmas=1; theme_chosen=1; theme_mode=1; game_state=ST_LOBBY;
    christmas_jingle_tried=christmas_jingle_ok=1;
    disco_ok=disco_level=0; eclipse_music_ok=eclipse_music_level=0;
    lobby_playing=1; lobby_winter_playing=1; winter_playing=0;
    lobby_music_current=LOBBY_MUSIC_WINTER;
    assert(christmas_music_active()==1);
    update_christmas_jingle();
    assert(lobby_playing==0 && lobby_winter_playing==0 && winter_playing==1);
    game_state=ST_BOSS;
    assert(christmas_music_active()==0);
    update_christmas_jingle(); assert(winter_playing==0);
    game_state=ST_LOBBY; winter_playing=1; eclipse_music_level=0.2;
    update_christmas_jingle(); assert(winter_playing==0);
    eclipse_music_level=0; update_christmas_jingle(); assert(winter_playing==1);
    disco_level=0.1; update_christmas_jingle(); assert(winter_playing==0);
    state_destroy(); puts("winter music does not overlap lobby tracks, bosses or priority themes OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-winter-music-") as d:
    source, exe = Path(d) / "test.c", Path(d) / "test"
    source.write_text(SOURCE)
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-ffunction-sections", "-fdata-sections",
                    "-I", str(ROOT), "-I", str(ROOT / "src"), "-I", str(ROOT / "tools/host_test/stub"),
                    str(source), "-Wl,--gc-sections", "-lm", "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
