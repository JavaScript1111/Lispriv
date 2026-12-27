#!/usr/bin/env python3
"""Side dodges, no stamina bar, punch reach and lunge regression."""
import os, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
harness=r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
static void swipe_dodge(int side, int id) {
    double cx = (dodge_pad_x(-1) + dodge_pad_x(1)) / 2, y = dodge_pad_y();
    touch_game(cx,y,0,id);
    touch_game(cx+side*38,y,2,id);
    touch_game(cx+side*38,y,1,id);
}
int main(void) {
    screen_w=1280; screen_h=720; state_create();
    assert(punch_reach==82 && punch_width==82);
    assert(enemy_punch_reach==82 && enemy_punch_width==82);
    assert(fabs(punch_lunge_distance-20.0)<1e-9);
    for (int mode=0;mode<3;mode++) {
        game_state = mode==0 ? ST_SOLO : mode==1 ? ST_ONLINE : ST_BOSS;
        player_class=CLASS_ORDINARY; reset_battle(); battle_intro_t=0; online_ready=1;
        finished=0; player->hp=player->max_hp=100; player->x=600; player->y=400;
        player->angle=0; dt=0.02; death_reset();
        adm_reset_log(); text_watch("Stamina"); draw_controls();
        assert(!stub_watch_hit && adm_has_text("<") && adm_has_text(">"));
        int joy_bg=0, slider_bg=0;
        for (int j=0;j<adm_circle_n;j++)
            if (fabs(adm_circle_xs[j]-joy.x)<0.01 && fabs(adm_circle_ys[j]-joy.y)<0.01 &&
                fabs(adm_circle_rs[j]-joy.r)<0.01 && adm_circle_colors[j]==ui_alpha_color(0,0.20)) joy_bg++;
        for (int j=0;j<adm_rr_color_n;j++) {
            if (adm_rr_colors[j]==ui_alpha_color(0,0.20)) slider_bg++;
            assert((adm_rr_colors[j]&0xffffffu)!=0xffffffu); /* no opaque white slider plate */
        }
        assert(joy_bg==1 && slider_bg==1);
        touch_game(joy.x,joy.y,0,100); assert(joy_id==100);
        double cx=(dodge_pad_x(-1)+dodge_pad_x(1))/2, cy=dodge_pad_y();
        touch_game(cx,cy,0,101);
        touch_game(cx+12,cy,2,101); touch_game(cx+12,cy,3,101);
        assert(dodge_slider_id==-1 && joy_id==100 && quick_dash_t==0); /* cancel only this finger */
        touch_game(cx,cy,0,101);
        touch_game(cx-10,cy,2,101); assert(quick_dash_t==0); /* dead zone */
        touch_game(cx-38,cy,2,101);
        assert(dodge_slider_offset<0 && quick_dash_dy==-1);
        touch_game(cx+38,cy,2,101); /* no retrigger while held */
        assert(dodge_right_cd==0 && quick_dash_dy==-1);
        touch_game(cx+38,cy,1,101); assert(dodge_slider_id==-1 && dodge_slider_offset==0);
        assert(joy_id==100); /* a second finger never releases the joystick */
        assert(dodge_left_cd==2 && dodge_right_cd==0 && quick_dash_t==0.40 && dodge_invuln==0.40);
        adm_reset_log(); draw_controls();
        int twos=0; for (int j=0;j<adm_text_n;j++) if (!strcmp(adm_text[j],"2")) twos++;
        assert(twos==1 && adm_has_text(">")); /* only the pressed pad counts down */
        recording_show_native_controls(); assert(strstr(stub_recording_control_labels,"\n2\n"));
        assert(fabs(quick_dash_dx)<1e-6 && quick_dash_dy < -0.99);
        double hp=player->hp, x=player->x, y=player->y;
        take_damage_at(5, x+10,y); assert(player->hp==hp);
        move_player(); assert(player->y < y && fabs(player->x-x)<0.01);
        swipe_dodge(1,102);
        assert(quick_dash_dy < -0.99 && dodge_right_cd==0); /* cannot interrupt an active dodge */
        for(int i=0;i<20;i++) { move_player(); tick_quick_dash(); tick_revive(); }
        assert(quick_dash_t==0 && dodge_left_cd>1.5 && dodge_right_cd==0);
        double first_y=player->y;
        assert(y-first_y>330 && y-first_y < azum_dash_speed * azum_dash_time);
        swipe_dodge(1,103);
        assert(quick_dash_dy>0.99 && dodge_right_cd==2 && dodge_left_cd>1.5);
        recording_show_native_controls(); assert(strstr(stub_recording_control_labels,"\n2\n"));
        for(int i=0;i<110;i++) {
            if (quick_dash_t > 0) move_player();
            tick_quick_dash(); tick_revive();
            if (i==39) {
                recording_show_native_controls();
                assert(strstr(stub_recording_control_labels,"\n1\n"));
                size_t len=strlen(stub_recording_control_labels);
                assert(len>=2 && !strcmp(stub_recording_control_labels+len-2,"\n2"));
                assert(stub_recording_controls[14]==0 && stub_recording_controls[38]==0);
            }
            if (i==55) {
                adm_reset_log(); draw_controls();
                int ones=0; for (int j=0;j<adm_text_n;j++) if (!strcmp(adm_text[j],"1")) ones++;
                assert(ones>=1);
            }
        }
        assert(player->y-first_y>330);
        assert(dodge_left_cd==0 && dodge_right_cd==0 && dodge_invuln==0 && quick_dash_t==0);
        take_damage(1); assert(player->hp < hp); hp=player->hp;
        swipe_dodge(1,104);
        assert(quick_dash_dy>0.99 && dodge_right_cd>0 && dodge_left_cd==0);
        /* Existing class quick dash is separate and works once no dodge is active. */
        quick_dash_t=0; dodge_left_cd=0; dodge_right_cd=0; dodge_invuln=0; revive_prot=0; quick_dash_cd=0;
        fire_quick_dash(); assert(quick_dash_t>0);
    }
    /* Slider directions follow the fighter, not screen axes, for every angle. */
    for (int k=0;k<4;k++) for (int side=-1;side<=1;side+=2) {
        game_state=ST_SOLO; reset_battle(); finished=0; battle_intro_t=0; death_reset();
        player->hp=player->max_hp=100; player->angle=k*pi/2;
        swipe_dodge(side,700+k*2+(side>0));
        assert(fabs(quick_dash_dx + side*sin(player->angle))<1e-9);
        assert(fabs(quick_dash_dy - side*cos(player->angle))<1e-9);
        assert(fabs(quick_dash_dx*cos(player->angle)+quick_dash_dy*sin(player->angle))<1e-9);
        assert((side<0 ? dodge_left_cd : dodge_right_cd)==DODGE_COOLDOWN);
    }
    /* A change of walking direction on the punch frame must not use the
     * previous frame's punch vector. Compare against walking alone. */
    game_state=ST_ONLINE; reset_battle(); online_ready=1; finished=0;
    player_class=CLASS_ORDINARY; dt=0.02; player->x=600; player->y=350;
    player->angle=0; player_vel_reset(); joy.dx=0; joy.dy=1;
    double start_y=player->y;
    for (int i=0;i<8;i++) player_walk_move(player_walk_speed());
    double walk_distance=player->y-start_y;
    player->x=600; player->y=start_y; player->angle=0; player_vel_reset();
    start_punch_now();
    for (int i=0;i<8;i++) { player_walk_move(player_walk_speed()); tick_punch_lunge(); }
    assert(fabs((player->y-start_y)-walk_distance-punch_lunge_distance)<0.01);
    assert(fabs(player->x-600)<0.01);

    /* The solo bot commits to the same protected dodge and cooldown. */
    game_state=ST_SOLO; reset_battle(); finished=0; player_class=enemy_class=CLASS_ORDINARY;
    player->x=400; player->y=400; enemy->x=650; enemy->y=400;
    enemy->hp=enemy->max_hp=20; enemy->stun=enemy->freeze=0;
    enemy_super_cd=enemy_quick_dash_cd=enemy_xmas_cd=999; punch_enemy_push_left=0;
    enemy_revive_prot=0; ice_reset(); dt=0.02;
    enemy_begin_dodge(1,0);
    assert(enemy->state==4 && enemy->dodge_cd==DODGE_COOLDOWN && enemy_revive_prot==DODGE_TIME);
    double ex=enemy->x, ey=enemy->y, ehp=enemy->hp;
    enemy_apply_damage(2); assert(enemy->hp==ehp);
    for(int i=0;i<20;i++) update_enemy();
    assert(enemy->state==0 && enemy->dodge_cd>1.55);
    assert(dist(ex,ey,enemy->x,enemy->y)>330);
    enemy_revive_prot=0; enemy_apply_damage(2); assert(enemy->hp<ehp);
    /* A large frame step must still sweep against a solid normal wall. */
    ice_reset(); ice_blocks[0].on=ice_blocks[0].wall=ice_blocks[0].a=1;
    ice_blocks[0].x=600; ice_blocks[0].y=400; ice_blocks[0].rx=30; ice_blocks[0].ry=100;
    enemy->x=500; enemy->y=400; enemy->stun=0; enemy->state=0; enemy->dodge_cd=0;
    enemy_begin_dodge(0,1); enemy->dodge_x=1; enemy->dodge_y=0;
    dt=0.40; update_enemy();
    assert(enemy->x < 600-30-enemy_half()+0.01 && (enemy->state==0 || enemy->state==5));
    ice_reset(); dt=0.02;

    /* At common display sizes dodge controls do not overlap snowball or punch,
     * and disabling snowballs closes the gap between the two upper abilities. */
    for (int w=540; w<=1280; w+=370) {
        screen_w=w; screen_h=720; game_state=ST_SOLO; stub_christmas=0; reset_battle();
        assert(dodge_pad_y()==atk_y);
        assert(christmas_pad_x()==atk_x);
        assert(dist(joy.x,joy.y,dodge_pad_x(-1),dodge_pad_y()) > joy.r+dodge_pad_r());
        player_class=CLASS_EBUC;
        battle_sync_super_layout();
        assert(atk2_x==atk_x && fabs((atk2_x-atk3_x)-116)<1e-9);
        assert(dist(atk2_x,atk2_y,atk3_x,atk3_y) > 2*battle_super_pad_r());
        assert(dist(atk2_x,atk2_y,atk_x,atk_y) > battle_super_pad_r()+battle_pad_r());
        stub_christmas=1;
        battle_sync_super_layout();
        assert(atk3_x < christmas_pad_x() && christmas_pad_x() < atk2_x);
        assert(christmas_pad_y()==atk2_y && atk2_y==atk3_y);
        assert(dist(christmas_pad_x(),christmas_pad_y(),atk2_x,atk2_y) > christmas_pad_r()+14+battle_super_pad_r());
        assert(dist(christmas_pad_x(),christmas_pad_y(),atk3_x,atk3_y) > christmas_pad_r()+14+battle_super_pad_r());
        assert(dodge_pad_x(-1)<dodge_pad_x(1) && dodge_pad_x(1)<atk_x);
        assert(dist(dodge_pad_x(-1),dodge_pad_y(),dodge_pad_x(1),dodge_pad_y()) > 2*dodge_pad_r());
        for (int side=-1;side<=1;side+=2) {
            assert(dist(dodge_pad_x(side),dodge_pad_y(),atk2_x,atk2_y) > dodge_pad_r()+battle_super_pad_r());
            assert(dist(dodge_pad_x(side),dodge_pad_y(),atk3_x,atk3_y) > dodge_pad_r()+battle_super_pad_r());
            assert(dist(dodge_pad_x(side),dodge_pad_y(),atk_x,atk_y) > dodge_pad_r()+battle_pad_r());
            assert(dist(dodge_pad_x(side),dodge_pad_y(),christmas_pad_x(),christmas_pad_y()) > dodge_pad_r()+christmas_pad_r()+14);
        }
        player_class=CLASS_ORDINARY;
        assert(christmas_pad_x()==atk_x && christmas_pad_y()==atk2_y);
        assert(dist(christmas_pad_x(),christmas_pad_y(),atk_x,atk_y)>christmas_pad_r()+14+battle_pad_r());
        for (int side=-1;side<=1;side+=2)
            assert(dist(dodge_pad_x(side),dodge_pad_y(),christmas_pad_x(),christmas_pad_y()) > dodge_pad_r()+christmas_pad_r()+14);
        stub_christmas=0;
    }
    screen_w=1280; screen_h=720; game_state=ST_SOLO; reset_battle(); player_class=CLASS_EBUC;
    battle_intro_t=0; stub_christmas=1; finished=0; christmas_reset();
    assert(christmas_pad_hit(atk2_x,atk2_y)==0 && christmas_pad_hit(atk3_x,atk3_y)==0);
    assert(christmas_pad_hit(christmas_pad_x(),christmas_pad_y())==1);
    touch_game(christmas_pad_x(),christmas_pad_y(),0,190);
    assert(xmas_cd > 0 && xmas_balls[0].active==1);
    player_class=CLASS_ORDINARY; christmas_reset();
    assert(christmas_pad_x()==atk_x);
    assert(!christmas_pad_hit(atk_x,atk_y));
    touch_game(christmas_pad_x(),christmas_pad_y(),0,191);
    assert(xmas_cd > 0 && xmas_balls[0].active==1);
    stub_christmas=0;
    /* Online hit callbacks consume the shot but do not apply damage or recoil. */
    game_state=ST_ONLINE; player_class=CLASS_ORDINARY; reset_battle(); online_ready=1;
    battle_intro_t=0; finished=0; death_reset(); player->hp=player->max_hp=100;
    player->x=600; player->y=400; player->angle=0; dt=0.02;
    stub_net_slot=0; stub_online[1]=1; stub_ralive[1]=1; stub_class[1]=CLASS_ORDINARY;
    arr_set(remotes,remote_fields,1); arr_set(remotes,remote_fields+5,1);
    arr_set(remotes,remote_fields+10,CLASS_ORDINARY);
    arr_set(remotes,remote_fields+1,player->x-50); arr_set(remotes,remote_fields+2,player->y);
    arr_set(remotes,remote_fields+3,0); stub_rpunch[1]=1;
    fire_dodge(-1); start_remote_punch(1); update_remote_punches();
    assert(player->hp==100 && punch_player_push_left==0);
    /* Mirrored recording contains both controls. */
    recording_show_native_controls();
    assert(stub_recording_controls_count==40 && stub_recording_controls[13]>0 && stub_recording_controls[37]>0);
    assert(strstr(stub_recording_control_labels,"\n2\n"));
    dodge_left_cd=0; dodge_right_cd=0; recording_show_native_controls();
    assert(strstr(stub_recording_control_labels,"<") && strstr(stub_recording_control_labels,">"));
    state_destroy(); puts("fighter-relative slider, translucent backgrounds, multitouch, dodge cooldowns, protection and recording OK");
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-dodge-') as d:
    c=Path(d)/'test.c'; exe=Path(d)/'test'; c.write_text(harness)
    subprocess.run([os.environ.get('CC','cc'),'-std=c99','-ffunction-sections','-fdata-sections',
      '-I',str(ROOT),'-I',str(ROOT/'src'),'-I',str(ROOT/'tools/host_test/stub'),str(c),
      '-Wl,--gc-sections','-lm','-o',str(exe)],cwd=ROOT,check=True)
    subprocess.run([str(exe)],cwd=ROOT,check=True)
