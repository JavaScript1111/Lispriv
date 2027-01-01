#!/usr/bin/env python3
"""Host smoke test for the vertical shell (src/game/game.c).

Compiles the shell with stub runtime/network functions (1080x1920 portrait
surface), drives it through nick/password entry and the account button,
and asserts the worker thread calls net_auth against the horror-game1
database and the feed screen draws afterwards. No game code remains."""
from __future__ import annotations

import os
import shlex
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

HARNESS = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int screen_w = 1080, screen_h = 1920;
static int kb_visible, draw_calls, auth_url_ok;
static char kb_text[256];
static char seen_nick[64], seen_pass[64];
static char seen_key[64];
void rect(float x,float y,float w,float h,uint32_t c){(void)x;(void)y;(void)w;(void)h;(void)c;draw_calls++;}
void circle(float x,float y,float r,uint32_t c){(void)x;(void)y;(void)r;(void)c;draw_calls++;}
void line(float a,float b,float c,float d,float t,uint32_t col){(void)a;(void)b;(void)c;(void)d;(void)t;(void)col;draw_calls++;}
void text_scaled(const char*s,float x,float y,uint32_t c,float sc){(void)s;(void)x;(void)y;(void)c;(void)sc;draw_calls++;}
int text_ink_width(const char*s){return (int)strlen(s)*10;}
void cb_button_gradient(float x,float y,float w,float h,float r,uint32_t c){(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;draw_calls++;}
void keyboard_show(void){kb_visible=1;}
void keyboard_hide(void){kb_visible=0;}
void keyboard_clear(void){kb_text[0]=0;}
void keyboard_type(const char*t){snprintf(kb_text,sizeof(kb_text),"%s",t);}
void keyboard_get_text_to(char*dst,size_t cap){snprintf(dst,cap,"%s",kb_text);}
int keyboard_visible(void){return kb_visible;}
struct AAssetManager; struct Buffer;
void game_init(struct AAssetManager*); void game_update(void); void game_draw(struct Buffer*);
void game_touch(float,float,int,int); int game_back(void); void game_reset(void); void game_bye(void);
void net_set_firebase_key(const char*k){snprintf(seen_key,sizeof(seen_key),"%s",k);}
double net_auth(const char*url,const char*nick,const char*pass){
  auth_url_ok = url && strstr(url,"horror-game1-default-rtdb")!=NULL;
  snprintf(seen_nick,sizeof(seen_nick),"%s",nick); snprintf(seen_pass,sizeof(seen_pass),"%s",pass);
  return 2; /* NET_LOGIN_OK */
}
void net_connect(const char*url,const char*room){(void)url;(void)room;}
void net_logout(void){}
int main(void){
  game_init(NULL);
  assert(seen_key[0]==0);
  game_draw(NULL); assert(draw_calls>0);
  game_touch(540, 700, 0, 0); assert(kb_visible==1);
  snprintf(kb_text,sizeof(kb_text),"horror_fan");
  game_update();
  float py = 652.8f + 119.04f + 42.24f + 60;
  game_touch(540, py, 0, 0);
  snprintf(kb_text,sizeof(kb_text),"secret1");
  float by = py - 60 + 119.04f + 57.6f + 60;
  game_touch(540, by, 0, 0);
  for(int i=0;i<200;i++){game_update(); usleep(5000); if(auth_url_ok) break;}
  game_update();
  assert(auth_url_ok && strcmp(seen_nick,"horror_fan")==0 && strcmp(seen_pass,"secret1")==0);
  int before=draw_calls; game_draw(NULL); assert(draw_calls>before);
  assert(game_back()==1);
  game_bye(); game_reset();
  puts("vertical shell: login fields, account auth thread, feed draw OK");
  return 0;
}
'''


def main() -> int:
    compiler = shlex.split(os.environ.get("CC", "cc"))
    with tempfile.TemporaryDirectory(prefix="cb4-shell-") as directory:
        temp = Path(directory)
        source = temp / "test.c"
        binary = temp / "test"
        source.write_text(HARNESS + '\n#include "game/game.c"\n', encoding="utf-8")
        subprocess.run(
            [
                *compiler,
                "-std=c99",
                "-Wall",
                "-Wextra",
                "-D_POSIX_C_SOURCE=200809L",
                "-D_DEFAULT_SOURCE",
                "-Werror=implicit-function-declaration",
                "-I",
                str(ROOT / "src"),
                "-I",
                str(ROOT),
                "-I",
                str(ROOT / "tools/host_test/stub"),
                str(source),
                "-lm",
                "-lpthread",
                "-o",
                str(binary),
            ],
            cwd=ROOT,
            check=True,
        )
        subprocess.run([str(binary)], cwd=ROOT, check=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
