#!/usr/bin/env python3
"""Actual hit feedback, temporary particles, low-HP walking and vignette."""
import os, subprocess, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
SOURCE = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
static int active(void) { int n=0; for(int i=0;i<IMPACT_PARTICLES;i++) if(impact_particles[i].life>0) n++; return n; }
int main(void) {
    screen_w=1280; screen_h=720; state_create(); game_state=ST_SOLO;
    player_class=CLASS_ORDINARY; enemy_class=CLASS_ORDINARY; reset_battle();
    finished=0; death_reset(); player->max_hp=20; player->hp=20;
    player_level=0; player_freeze=player_santa_slow=0; player_block=0; quick_dash_boost_t=0;
    double normal=player_walk_speed();
    assert(fabs(normal - joy_speed*CUBE_SPEED_MULT*0.70*1.05)<1e-6);
    assert(player_low_hp_amount()==0);
    adm_reset_log(); draw_vignette(); assert((last_ground_fill & 0xffffffu)==0);
    player->hp=3*punch_damage;
    assert(fabs(player_walk_speed()/normal-0.75)<1e-9);
    assert(player_low_hp_amount()==1);
    adm_reset_log(); draw_vignette(); assert((last_ground_fill & 0xffffffu)==0x910000u);
    /* Leaving a battle at low HP must never keep the lobby red. */
    game_state=ST_LOBBY;
    assert(player_low_hp_amount()==0);
    adm_reset_log(); draw_vignette(); assert((last_ground_fill & 0xffffffu)==0);
    game_state=ST_SOLO;
    player->hp=6*punch_damage; assert(fabs(player_walk_speed()/normal-1)<1e-9);
    player->hp=4.5*punch_damage; assert(fabs(player_walk_speed()/normal-0.875)<1e-9);
    player->hp=20; player->x=300;player->y=300; enemy->x=400;enemy->y=300;
    dodge_invuln=0; revive_prot=0; player_class=CLASS_ORDINARY; player_block=0;
    impact_reset(); death_punch_context=1; take_damage_at(1,400,300); death_punch_context=0;
    int drops=0, puddles=0, sparks=0; double max_r=0;
    for(int i=0;i<IMPACT_PARTICLES;i++) if(impact_particles[i].life>0) {
        if(impact_particles[i].blood) { drops++; puddles+=impact_particles[i].puddle; if(impact_particles[i].radius>max_r) max_r=impact_particles[i].radius; }
        else sparks++;
    }
    assert(puddles==1 && drops>=5 && drops<=10 && sparks>=3 && sparks<=5 && max_r>=10.5);
    assert(impact_opacity(&impact_particles[0])==0);
    dt=0.04; impact_tick(); double first=impact_opacity(&impact_particles[0]);
    impact_tick(); assert(impact_opacity(&impact_particles[0])>first);
    adm_reset_log(); draw_impact_blood(); draw_impact_particles();
    assert((adm_has_rgb(0xA81424u) || adm_has_rgb(0xB81828u) || adm_has_rgb(0xCA1F30u)) && adm_has_rgb(0xFFFFFFu));
    impact_reset(); dodge_invuln=1; death_punch_context=1; take_damage_at(1,400,300); death_punch_context=0;
    assert(active()==0); dodge_invuln=0;
    /* Random scatter produces varied droplet counts/sizes across hits. */
    int seen_diff=0; double prev_r=-1; int prev_n=-1;
    for(int h=0; h<12; h++) {
        impact_reset(); impact_emit(300,300,450,300,0,1,1,-3,-3);
        int n=active(); double r0=impact_particles[0].radius;
        if(prev_n>=0 && (n!=prev_n || fabs(r0-prev_r)>0.1)) seen_diff=1;
        prev_n=n; prev_r=r0;
    }
    assert(seen_diff==1);
    impact_reset();
    enemy->hp=enemy->max_hp=20; enemy_revive_prot=0; egrab_parry_t=0;
    death_punch_context=1; enemy_apply_damage_at(1,300,300); death_punch_context=0;
    int hit_drops=0; for(int i=0;i<IMPACT_PARTICLES;i++) hit_drops+=(impact_particles[i].life>0 && impact_particles[i].blood);
    assert(hit_drops>=5 && hit_drops<=10);
    dt=0.1; for(int i=0;i<35;i++) impact_tick();
    /* Blood puddles linger ~5 seconds on the ground while sparks fade quickly. */
    int alive_blood=0, alive_sparks=0; for(int i=0;i<IMPACT_PARTICLES;i++) if(impact_particles[i].life>0) { if(impact_particles[i].blood) alive_blood++; else alive_sparks++; }
    assert(alive_blood==hit_drops && alive_sparks==0);
    for(int i=0;i<25;i++) impact_tick(); assert(active()==0);
    /* Overlapping fighters still keep blood visible and fade out smoothly. */
    impact_reset(); player->x=300; player->y=300; player->angle=0;
    enemy->x=340; enemy->y=300; enemy->angle=pi;
    impact_emit(300,300,340,300,0,player_scale,enemy_scale,-2,-1);
    int ov_n=active(); assert(ov_n>=8); dt=0.04; impact_tick();
    assert(active()==ov_n);
    impact_emit(1,1,0,0,0,1,1,-3,-3); reset_battle(); assert(active()==0);
    player->max_hp=0; assert(player_low_hp_amount()==0);
    puts("impact damage, glints, expiry, blocked hits, low HP speed and vignette OK");
    state_destroy(); return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-impact-') as d:
    src, exe = Path(d)/'test.c', Path(d)/'test'
    src.write_text(SOURCE)
    subprocess.run([os.environ.get('CC','cc'),'-std=c99','-ffunction-sections','-fdata-sections',
        '-I',str(ROOT),'-I',str(ROOT/'src'),'-I',str(ROOT/'tools/host_test/stub'),str(src),
        '-Wl,--gc-sections','-lm','-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
