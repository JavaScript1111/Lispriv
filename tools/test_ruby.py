#!/usr/bin/env python3
"""Focused access, stone-form transform, push, self-damage and crash tests."""
import json
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
rules = json.loads((ROOT / 'firebase.rules.json').read_text())['rules']
r = rules['rooms']['$room']['players']['$slot']['cls']['.validate']
assert 'newData.val() <= 7' in r
assert 'newData.val() <= 3' in rules['rooms']['$room']['players']['$slot']['skin']['.validate']
sync = (ROOT / 'src/engine/network/room_sync.inc').read_text()
assert '\\\"punch\\\":%.1f' in sync
assert '\\\"crash\\\":%.0f' in sync
assert '\\\"form\\\":%.0f' in sync
assert 'net_player_crash' in (ROOT / 'src/engine/network.h').read_text()
assert 'net_player_form' in (ROOT / 'src/engine/network.h').read_text()
rules = json.loads((ROOT / 'firebase.rules.json').read_text())['rules']
assert 'newData.val() == 0 || newData.val() == 1' in rules['rooms']['$room']['players']['$slot']['crash']['.validate']
assert 'newData.val() == 2' in rules['rooms']['$room']['players']['$slot']['form']['.validate']
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w = 1280; screen_h = 720;
    state_create();
    death_killer = DEATH_KILLER_LOCAL; death_actor = DEATH_ACTOR_ENEMY;
    assert(fabs(death_strike_distance() -
           (death_killer_sprite_half() + death_victim_sprite_half() - DEATH_STRIKE_OVERLAP) * 1.10) < 1e-8);
    death_reset();
    stub_login_status = 2; stub_local_profile = 0;
    snprintf(stub_login_nick, sizeof(stub_login_nick), "qwertyuiopajcb");
    assert(!ruby_allowed() && !class_visible(CLASS_RUBY));
    pick_class(CLASS_RUBY); assert(player_class != CLASS_RUBY);
    snprintf(stub_login_nick, sizeof(stub_login_nick), "Dimasi4ek229");
    assert(ruby_allowed() && class_visible(CLASS_RUBY));
    stub_local_profile = 1; assert(!ruby_allowed()); stub_local_profile = 0;
    pick_class(CLASS_RUBY); assert(player_class == CLASS_RUBY);
    game_state = ST_SOLO;
    reset_battle();
    /* The existing level screen opens upgrades in sequence, persists both
     * selected and unlocked levels, and each upgrade changes the stated skill. */
    set_class_progress(CLASS_RUBY, 0, 0);
    cups = 100000; level_action(CLASS_RUBY, 1);
    assert(class_level_of(CLASS_RUBY) == 1 && class_unlocked_of(CLASS_RUBY) == 1);
    level_action(CLASS_RUBY, 2); level_action(CLASS_RUBY, 3); level_action(CLASS_RUBY, 4);
    assert(player_level == 4 && stub_ruby_level == 4 && stub_ruby_unlocked == 4);
    select_level(CLASS_RUBY, 2);
    assert(player_level == 2 && stub_ruby_level == 2 && stub_ruby_unlocked == 4);
    /* Stone (super1) transforms Ruby into an object; the form is permanent
     * until cycled again. offline the pads have no cooldown. */
    player->max_hp = 100; player->hp = 50; ruby_drain_t = 999; dt = 1;
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE && ruby_form_t == RUBY_FORM_TIME && super_cd == 0);
    for (int i = 0; i < 4; i++) tick_second_super();
    assert(ruby_form == RUBY_FORM_STONE && ruby_form_t == RUBY_FORM_TIME);
    assert(fabs(player->hp - (50 + 100 * 0.16 * 4 / RUBY_FORM_TIME)) < 1e-6);
    /* The first pad is always Run (normal form only); the switch pad
     * cycles stone -> ice -> normal Ruby. */
    reset_second_super(); super_cd = 0;
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE);
    fire_super4(); assert(ruby_form == RUBY_FORM_ICE);
    fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL && ruby_form_t == 0);
    /* The switch pad runs the same cycle and never changes the class:
     * first press stone, second ice, third back to normal ruby. */
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE && player_class == CLASS_RUBY);
    fire_super4(); assert(ruby_form == RUBY_FORM_ICE && player_class == CLASS_RUBY);
    fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL && ruby_form_t == 0 && player_class == CLASS_RUBY);
    /* Stone rolls wall half-extents like the arena walls (25..80 each);
     * ice is an exact arena ice block copy (radius ICE_HALF). */
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE && ruby_block_rx >= 25 && ruby_block_rx <= 80 &&
                         ruby_block_ry >= 25 && ruby_block_ry <= 80);
    fire_super4(); assert(ruby_form == RUBY_FORM_ICE && ruby_block_r == ICE_HALF);
    fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL);
    /* Run (normal form only): fire_super starts the 9s run, the speed
     * rises smoothly, the run keeps going after the joystick is released,
     * and the pad does nothing while stone or ice. */
    joy.dx = 1; joy.dy = 0; dt = 0.05;
    fire_super(); assert(ruby_form == RUBY_FORM_NORMAL && ruby_run_t == RUBY_RUN_TIME);
    tick_second_super();
    assert(ruby_override_on == 1 && ruby_override_vx > 0 && ruby_run_speed > 0);
    { double slow = ruby_run_speed;
      for (int i = 0; i < 60; i++) tick_second_super();
      assert(ruby_run_speed > slow && ruby_override_on == 1 && ruby_override_vx > 0);
      /* settles at 1.785x the base cube speed (1.7 + 5%). */
      assert(fabs(ruby_run_speed - joy_speed * CUBE_SPEED_MULT * 1.785) < 1.0); }
    /* no stopping while the ability lasts: joystick released, still runs. */
    joy.dx = 0; joy.dy = 0;
    tick_second_super();
    assert(ruby_override_on == 1 && ruby_override_vx > 0);
    /* riding over the enemy while running deals visible damage and shoves
     * it aside, while ruby keeps running straight through (no rebound), on
     * a short cooldown so it does not drain every tick. */
    enemy->hp = 100; enemy->x = player->x + 10; enemy->y = player->y; ruby_run_hit_cd = 0;
    { double ex0 = enemy->x;
      tick_second_super();
      assert(fabs(enemy->hp - 97) < 1e-6);
      assert(enemy->x > ex0 + 15);
      assert(ruby_bounce_vx == 0 && ruby_boost_t < 0); }
    { double after_hit = enemy->hp;
      tick_second_super();
      assert(enemy->hp == after_hit); }
    /* while running ruby cannot punch: the attack only bounces. */
    ice_reset(); player->x = battle_world_w() * 0.5; player->y = battle_world_h() * 0.5;
    { double pl = punch_left;
      fire_punch();
      assert(punch_left == pl && ruby_run_aim_t == 0); }
    /* all damage taken while running is reduced by 70%. */
    dodge_invuln = 0; player_block = 0;
    player->hp = 50; take_damage(10);
    assert(fabs(player->hp - 47) < 1e-6);
    /* during the brief bounce stop, 90% of damage is absorbed. */
    ruby_run_aim_t = 1; player->hp = 50; take_damage(10);
    assert(fabs(player->hp - 49) < 1e-6);
    ruby_run_aim_t = 0;
    /* arena edges count as walls too, from a distance (no contact needed). */
    ice_reset(); player->x = player->size + 20; player->y = 300;
    { double nx = 0, ny = 0;
      assert(ruby_near_wall(&nx, &ny) == 1 && nx > 0.9 && fabs(ny) < 0.1); }
    /* round ice blocks are obstacles for the bounce too. */
    ice_reset(); IceBlock *rb = &ice_blocks[0];
    rb->on = 1; rb->wall = 0; rb->x = 500; rb->y = 300; rb->r = 40;
    player->x = 500 - 40 - player->size - 10; player->y = 300;
    { double nx = 0, ny = 0;
      assert(ruby_near_wall(&nx, &ny) == 1 && nx < -0.9 && fabs(ny) < 0.1); }
    /* beside an obstacle an attack press stops briefly, then jumps. with
     * the joystick pushed into the obstacle the jump flies forward over
     * it; with the joystick away it follows the joystick. */
    ice_reset(); IceBlock *w0 = &ice_blocks[0];
    w0->on = 1; w0->wall = 1; w0->a = 1; w0->x = 500; w0->y = 300; w0->rx = 60; w0->ry = 30;
    player->x = 500 - 60 - player->size - 5; player->y = 300; player->angle = 0;
    { double nx = 0, ny = 0;
      assert(ruby_near_wall(&nx, &ny) == 1 && nx < -0.9 && fabs(ny) < 0.1); }
    joy.dx = 1; joy.dy = 0; /* into the wall: jump forward over it */
    fire_punch();
    assert(ruby_run_aim_t == RUBY_RUN_AIM_TIME && ruby_bounce_vx == 0 && ruby_wall_nx < -0.9 && ruby_aim_idx >= 0);
    { double ehp0 = enemy->hp;
      for (int i = 0; i < 10; i++) tick_second_super();
      assert(fabs(enemy->hp - (ehp0 - RUBY_BOUNCE_DAMAGE)) < 1e-6); }
    assert(ruby_bounce_vx > 30 && ruby_jump_skip >= 0);
    /* the bounce cooldown blocks an immediate second attack-bounce. */
    assert(ruby_bounce_cd > 0);
    fire_punch();
    assert(ruby_run_aim_t == 0);
    for (int i = 0; i < 10; i++) tick_second_super();
    assert(ruby_bounce_cd <= 0);
    joy.dx = -1; joy.dy = 0; /* away from the wall: joystick wins */
    fire_punch();
    assert(ruby_run_aim_t == RUBY_RUN_AIM_TIME && ruby_bounce_vx == 0);
    for (int i = 0; i < 10; i++) tick_second_super();
    assert(ruby_bounce_vx < -30 && ruby_jump_skip < 0);
    /* no sticking: steering into the wall slides along it instead of
     * pressing in - the into-wall velocity component is removed. */
    ruby_bounce_vx = 0; ruby_bounce_vy = 0;
    joy.dx = 1; joy.dy = 0;
    for (int i = 0; i < 8; i++) tick_second_super();
    assert(ruby_override_on == 1 && fabs(ruby_override_vx) < 1.0);
    /* after the bounce the run speed smoothly surges +45% over 1.5s, then
     * eases back to the normal run speed. */
    assert(ruby_boost_t >= 0);
    enemy->x = -1000; enemy->y = -1000;
    ice_reset(); player->x = battle_world_w() * 0.5; player->y = battle_world_h() * 0.5;
    joy.dx = -1; joy.dy = 0;
    for (int i = 0; i < 15; i++) tick_second_super();
    { double settle = joy_speed * CUBE_SPEED_MULT * 1.785;
      assert(ruby_override_vx < -settle * 1.1);
      for (int i = 0; i < 40; i++) tick_second_super();
      assert(ruby_boost_t < 0 && fabs(ruby_override_vx + settle) < 3.0); }
    ice_reset();
    /* the run expires after about RUBY_RUN_TIME and the normal pad
     * control comes back. */
    for (int i = 0; i < 220; i++) tick_second_super();
    assert(ruby_run_t <= 0 && ruby_override_on == 0);
    /* in stone or ice the run pad is inert. */
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE);
    fire_super(); assert(ruby_form == RUBY_FORM_STONE && ruby_run_t <= 0);
    fire_super4(); assert(ruby_form == RUBY_FORM_ICE);
    fire_super(); assert(ruby_form == RUBY_FORM_ICE && ruby_run_t <= 0);
    fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL);
    /* Push (super2) costs a fraction of HP and knocks foes back. */
    reset_second_super(); player->hp = 50; enemy->hp = 0;
    fire_super2(); assert(fabs(player->hp - 44) < 1e-6 && super2_cd == 5);
    select_level(CLASS_RUBY, 4); reset_second_super(); super_cd = 0; player->hp = 50;
    fire_super(); assert(super_cd == RUBY_RUN_CD);
    fire_super2(); assert(super2_cd == 4);
    /* Stone form: slow, damage-immune, no dash, permanent until cycled. */
    set_class_progress(CLASS_RUBY, 0, 0); sync_selected_class(); reset_battle();
    player->max_hp = 100; player->hp = 50; ruby_drain_t = 999; player_level = 2;
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE && ruby_form_t == RUBY_FORM_TIME && player->hp == 50);
    assert(player_walk_speed() < joy_speed * CUBE_SPEED_MULT * 0.2);
    take_damage(20); assert(player->hp == 50);
    fire_quick_dash(); assert(quick_dash_t == 0);
    dt = 1;
    for (int i = 0; i < 6; i++) tick_second_super();
    /* permanent: still stone long past the old form time, still immune. */
    assert(ruby_form == RUBY_FORM_STONE);
    assert(fabs(player->hp - 66) < 1e-6);
    take_damage(2); assert(fabs(player->hp - 66) < 1e-6);
    fire_super4(); fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL);
    take_damage(2); assert(player->hp < 66);
    /* Offline invisibility: no damage reaches the hidden ruby and the bot
     * loses its scent - a committed swing is dropped and it stays put. */
    reset_battle(); player->max_hp = 100; player->hp = 50; ruby_drain_t = 999;
    fire_super5(); assert(ruby_invis_t == RUBY_INVIS_TIME && ruby_offline_invisible() == 1);
    take_damage(20); assert(player->hp == 50);
    enemy->x = 100; enemy->y = 100; enemy->state = 2; enemy->state_time = 1; enemy->hit = 0;
    enemy->poison = 0; enemy->freeze = 0; enemy->cooldown = 0; dt = 0.05;
    update_enemy();
    assert(enemy->state == 0 && enemy->x == 100 && enemy->y == 100);
    ruby_invis_t = 0; assert(ruby_offline_invisible() == 0);
    take_damage(5); assert(player->hp < 50);
    /* boss levels are offline too: same invisibility and transform rules,
     * so the first press is a wall block, the second ice, the third ruby. */
    game_state = ST_BOSS; reset_second_super(); player->hp = 50;
    fire_super5(); assert(ruby_invis_t == RUBY_INVIS_TIME && ruby_offline_invisible() == 1);
    take_damage(20); assert(player->hp == 50);
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE && super_cd == 0);
    fire_super4(); assert(ruby_form == RUBY_FORM_ICE);
    fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL && ruby_invis_t == RUBY_INVIS_TIME);
    ruby_invis_t = 0;
    game_state = ST_SOLO;
    /* Stone/ice draw proof: the fighter sprite must not be drawn at all in
     * a transformed form - no tex/tex_tint/tex_alpha calls, only the arena
     * block roundrects. normal ruby draws the sprite again. */
    reset_second_super(); player->hp = 50; ruby_drain_t = 999;
    arr_set(fighter_looks, FLOOK_ME, LOOK_AZUM);
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE);
    { int gt0 = ground_tiles, rr0 = adm_rr_n, ff0 = fighter_fade_n, tr0 = tex_region_round_draws;
      draw_player_body_layer();
      assert(ground_tiles == gt0 && fighter_fade_n == ff0 && adm_rr_n > rr0 && tex_region_round_draws > tr0); }
    fire_super4(); assert(ruby_form == RUBY_FORM_ICE);
    { int gt0 = ground_tiles, rr0 = adm_rr_n, ff0 = fighter_fade_n;
      draw_player_body_layer();
      assert(ground_tiles == gt0 && fighter_fade_n == ff0 && adm_rr_n > rr0); }
    fire_super4(); assert(ruby_form == RUBY_FORM_NORMAL);
    { int gt0 = ground_tiles;
      draw_player_body_layer();
      assert(ground_tiles > gt0); }
    arr_set(fighter_looks, FLOOK_ME, LOOK_NONE);
    /* online rooms keep the level-based transform cooldown. */
    game_state = ST_ONLINE; reset_second_super(); super_cd = 0; player_level = 4;
    fire_super4(); assert(ruby_form == RUBY_FORM_STONE && super_cd == 10);
    game_state = ST_SOLO;
    /* Push renders a hit circle of RUBY_PUSH_RADIUS at the cast position. */
    screen_w = 1280; screen_h = 720; dt = 0.02;
    player->hp = 50; player->x = 400; player->y = 300; player->angle = 0;
    enemy->x = 460; enemy->y = 300; enemy->hp = 100; enemy->size = 25;
    double enemy_start = enemy->x;
    fire_super2(); assert(fabs(player->hp - 44) < 1e-6 && punch_enemy_push_left > 0);
    assert(ruby_push_t > 0 && show_hitboxes == 1);
    adm_last_circle_r = 0; draw_player_hitbox_layer();
    assert(fabs(adm_last_circle_r - RUBY_PUSH_RADIUS) < 1e-6 &&
           fabs(adm_last_circle_x - player->x) < 1e-6 && fabs(adm_last_circle_y - player->y) < 1e-6);
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(enemy->x > enemy_start && fabs(enemy->hp - 99.5) < 1e-8);
    /* Push hits foes behind Ruby (the blast is a circle, not a forward beam). */
    reset_second_super(); player->hp = 50; enemy->x = 350; enemy->y = 300;
    fire_super2(); assert(punch_enemy_push_left > 0);
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(enemy->x < 350);
    /* Foes outside the push radius are untouched. */
    reset_second_super(); player->hp = 50; enemy->x = 400; enemy->y = 500;
    fire_super2(); assert(punch_enemy_push_left == 0);
    /* Push is blocked by ice. */
    reset_second_super(); player->hp = 50; player->x = 400; player->y = 300; enemy->x = 460; enemy->y = 300;
    ice_reset(); ice_blocks[0].on = 1;
    ice_blocks[0].x = 430;
    ice_blocks[0].y = 300; ice_blocks[0].r = 15;
    fire_super2(); assert(punch_enemy_push_left == 0); /* blocked by ice */
    ice_reset();
    /* Push deals short-range damage once and knocks the enemy back. */
    reset_second_super(); player->hp = 50; player->x = 400; player->y = 300;
    enemy->x = 460; enemy->y = 300; enemy->hp = 100; enemy->size = 25;
    fire_super2();
    assert(punch_enemy_push_left > 0 && fabs(enemy->hp - 99.5) < 1e-8);
    reset_second_super(); game_state = ST_BOSS; player->hp = 50;
    player->x = 400; player->y = 300; enemy->x = 460; enemy->y = 300; enemy->hp = 100;
    fire_super2(); assert(punch_enemy_push_left > 0);
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(enemy->x > 460 && fabs(enemy->hp - 99.5) < 1e-8);
    game_state = ST_SOLO;
    reset_second_super(); player->hp = 0.5; dt = 1; tick_second_super();
    assert(player->hp == 0);
    /* Ruby uses an existing, invalid class/skin pair on the wire, so the
     * current database rules need no deployment. Decode only for the owner. */
    stub_net_slot = 0; stub_online[1] = 1; stub_ralive[1] = 1;
    stub_class[1] = CLASS_ORDINARY; stub_rskin[1] = 3;
    snprintf(stub_nicks[1], sizeof(stub_nicks[1]), "someone_else");
    read_remotes(); assert(arr_get(remotes, remote_fields + 10) == CLASS_ORDINARY);
    arr_set(remotes, remote_fields, 0);
    snprintf(stub_nicks[1], sizeof(stub_nicks[1]), "Dimasi4ek229");
    read_remotes(); assert(arr_get(remotes, remote_fields + 10) == CLASS_RUBY);
    stub_rpunch[1] = 1.5; start_remote_punch(1);
    assert(arr_get(remote_punches, punch_fields + 6) == 1);
    player_class = CLASS_ORDINARY; game_state = ST_ONLINE; finished = 0;
    death_reset(); player->max_hp = 100; player->hp = 100;
    player->x = battle_world_w() * 0.5; player->y = battle_world_h() * 0.5;
    stub_rx[1] = (player->x - 125) / battle_world_w(); stub_ry[1] = player->y / battle_world_h();
    arr_set(remotes, remote_fields + 1, player->x - 125); arr_set(remotes, remote_fields + 2, player->y);
    arr_set(remotes, remote_fields + 5, 1); start_remote_punch(1);
    update_remote_punches();
    assert(fabs(player->hp - 99.5) < 1e-8 && punch_player_push_left > 0);
    double player_start = player->x;
    dt = 0.02;
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(player->x > player_start + 145 && fabs(player->hp - 99.5) < 1e-8);
    update_remote_punches(); assert(fabs(player->hp - 99.5) < 1e-8); /* only once */
    /* Remote Ruby faces right, but a target behind must be pushed left. */
    punch_knockback_reset();
    stub_rx[1] = (player->x + 100) / battle_world_w(); stub_ry[1] = player->y / battle_world_h();
    arr_set(remotes, remote_fields + 1, player->x + 100);
    arr_set(remotes, remote_fields + 2, player->y);
    start_remote_punch(1); update_remote_punches();
    assert(punch_player_push_left > 0 && punch_player_push_dx < 0);
    punch_knockback_reset();
    stub_rx[1] = (player->x + 250) / battle_world_w();
    arr_set(remotes, remote_fields + 1, player->x + 250);
    start_remote_punch(1); update_remote_punches();
    assert(punch_player_push_left == 0 && arr_get(remote_punches, punch_fields) == 2);
    /* The push triggers Astra's parry but cannot damage or push through it. */
    player_class = CLASS_ASTRA; astra_parry_t = ASTRA_PARRY_TIME;
    player->hp = 100; revive_prot = 0; punch_knockback_reset();
    arr_set(remotes, remote_fields + 1, player->x - 100);
    arr_set(remotes, remote_fields + 2, player->y);
    start_remote_punch(1); update_remote_punches();
    assert(player->hp == 100 && punch_player_push_left == 0);
    /* A transformed Ruby (stone or ice) is immune to the remote push. */
    astra_parry_t = 0; player_class = CLASS_RUBY;
    ruby_form = RUBY_FORM_STONE; ruby_form_t = 2;
    start_remote_punch(1); update_remote_punches();
    assert(player->hp == 100 && punch_player_push_left == 0);
    ruby_form = RUBY_FORM_NORMAL; ruby_form_t = 0;
    snprintf(stub_nicks[1], sizeof(stub_nicks[1]), "someone_else");
    start_remote_punch(1); assert(arr_get(remote_punches, punch_fields + 6) == 0);
    /* A remote crash request ends this client too. */
    stub_net_slot = 0; stub_online[1] = 1;
    net_publish_crash(0);
    stub_crash[1] = 1; /* seed a remote crash on slot 1 */
    ds_clear_game_exit();
    read_remotes();
    assert(ds_game_exit_requested() == 1);
    ds_clear_game_exit();
    stub_crash[1] = 0;
    /* Ruby crash: solo exits instantly without any network publish. */
    player_class = CLASS_RUBY; game_state = ST_SOLO; finished = 0;
    player_stun = player_freeze = 0;
    net_publish_crash(0);
    ds_clear_game_exit();
    fire_super3();
    assert(ds_game_exit_requested() == 1);
    assert(net_player_crash(0) == 0); /* solo does not notify the server */
    ds_clear_game_exit();
    /* Online crash publishes the crash to the room first, then exits locally. */
    player_class = CLASS_RUBY; game_state = ST_ONLINE; finished = 0;
    player_stun = player_freeze = 0;
    net_publish_crash(0);
    ds_clear_game_exit();
    fire_super3();
    assert(net_player_crash(0) == 1); /* crash was published */
    assert(ds_game_exit_requested() == 1);
    ds_clear_game_exit();
    /* A crash request is ignored while stunned, frozen or grabbed. */
    net_publish_crash(0); player_stun = 1; ds_clear_game_exit();
    fire_super3();
    assert(ds_game_exit_requested() == 0 && net_player_crash(0) == 0); /* no publish, no exit */
    ds_clear_game_exit();
    state_destroy(); puts("Ruby access, stone-form, push, drain, lethal damage, crash and online identity OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-ruby-') as tmp:
    source, binary = Path(tmp) / 'test.c', Path(tmp) / 'test'
    source.write_text(harness)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-ffunction-sections', '-fdata-sections',
                    '-I', str(ROOT / 'src'), '-I', str(ROOT), '-I', str(ROOT / 'tools/host_test/stub'),
                    str(source), '-Wl,--gc-sections', '-lm', '-o', str(binary)], cwd=ROOT, check=True)
    subprocess.run([str(binary)], cwd=ROOT, check=True)
