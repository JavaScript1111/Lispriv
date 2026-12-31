/* second, class-specific super actions.  they are deliberately small,
 * direct actions rather than a mode switch hidden above the ultimate pad. */

/* normal combat pads are 60 px radius, so 51 px is exactly 15% smaller. */
static double battle_super_pad_r(void) { return 51; }

/* class supers are text-only.  do not bring back image glyphs on these pads. */
/* izum borrows combat actions from every powered class: azum (dash), santa
 * (snowflake, back), ebuc (turret, ball), astra (shield, strike), and
 * codecracker (over, cancel). life is deliberately excluded. */

static const char *izum_borrowed_label(void) {
    if (izum_first_ability == IZUM_BORROW_SNOW) return "Snowflake";
    if (izum_first_ability == IZUM_BORROW_BACK) return "Back";
    if (izum_first_ability == IZUM_BORROW_TURRET) return "Turret";
    if (izum_first_ability == IZUM_BORROW_BALL) return "Ball";
    if (izum_first_ability == IZUM_BORROW_SHIELD) return "Shield";
    if (izum_first_ability == IZUM_BORROW_STRIKE) return "Strike";
    if (izum_first_ability == IZUM_BORROW_OVERCLOCK) return "Over";
    if (izum_first_ability == IZUM_BORROW_CANCEL) return "Cancel";
    return "Dash";
}

static const char *super_label_for(double cls, double slot) {
    if (cls == CLASS_RUBY) {
        if (slot == 1) return language == 1 ? "Бег" : "Run";
        if (slot == 2) return "Push";
        if (slot == 3) return "Crash";
        if (slot == 4) return "Switch";
        if (slot == 5) return "Invis";
        return "Crash";
    }
    if (cls == CLASS_IZUM) return slot == 1 ? izum_borrowed_label() : "Reroll";
    if (cls == CLASS_AZUM) {
        return slot == 1 ? "Dash" : "Life";
    }
    if (cls == CLASS_SANTA) {
        return slot == 1 ? "Snowflake" : "Back";
    }
    if (cls == CLASS_EBUC) {
        return slot == 1 ? "Turret" : "Ball";
    }
    if (cls == CLASS_ASTRA) {
        return slot == 1 ? "Shield" : "Strike";
    }
    if (cls == CLASS_CODECRACKER) {
        return slot == 1 ? "Over" : "Cancel";
    }
    return "";
}

static void reset_second_super(void) {
    super2_cd = 0;
    santa_back_active = 0; santa_back_hit = 0;
    ruby_form = RUBY_FORM_NORMAL;
    ruby_form_t = 0;
    ruby_block_rx = 40;
    ruby_block_ry = 40;
    ruby_block_r = ICE_HALF;
    ruby_run_aim_t = 0;
    ruby_run_speed = 0;
    ruby_run_dir_x = 1;
    ruby_run_dir_y = 0;
    ruby_bounce_vx = 0;
    ruby_bounce_vy = 0;
    ruby_override_on = 0;
    ruby_override_vx = 0;
    ruby_override_vy = 0;
    ruby_run_t = 0;
    ruby_run_hit_cd = 0;
    ruby_wall_nx = 0;
    ruby_wall_ny = 1;
    ruby_boost_t = -1;
    ruby_bounce_cd = 0;
    ruby_jump_skip = -1;
    ruby_drain_t = 1;
    ruby_push_t = 0;
    ruby_invis_t = 0;
    ruby_switch_cls = 0;
    ruby_switch_t = 0;
    ruby_switch_from = 0;
    izum_reroll_cd = 0;
    /* a battle opens with a real borrowed ability, not an empty pad. */
    izum_first_ability = rand() % IZUM_BORROW_COUNT;
}

/* ruby run ability: normal form only, active for RUBY_RUN_TIME seconds.
 * the player keeps running in the joystick direction at a smoothly rising
 * speed; beside a wall an attack press stops briefly and then bounces
 * toward the joystick; ramming the enemy while running shaves its hp.
 * the movement tick applies the ruby_override velocity while it is on. */
static void ruby_activate_run(void) {
    if (player_class != CLASS_RUBY || ruby_form != RUBY_FORM_NORMAL || ruby_allowed() != 1 ||
        finished != 0 || player_stun > 0 || player_freeze > 0 || player_grabbed() == 1 || ruby_run_t > 0 || super_cd > 0) {
        return;
    }
    ruby_run_t = RUBY_RUN_TIME;
    super_cd = admin_cheat_nocd() == 1 ? 0 : RUBY_RUN_CD;
    ruby_run_speed = joy_speed * CUBE_SPEED_MULT * 0.7;
    ruby_run_dir_x = cos(player->angle);
    ruby_run_dir_y = sin(player->angle);
    ruby_run_aim_t = 0;
    ruby_run_hit_cd = 0;
    ruby_boost_t = -1;
    ruby_bounce_cd = 0;
    ruby_jump_skip = -1;
    ruby_bounce_vx = 0;
    ruby_bounce_vy = 0;
}

static void tick_ruby_run(void) {
    double jm = sqrt(joy.dx * joy.dx + joy.dy * joy.dy);
    if (player_class != CLASS_RUBY || ruby_form != RUBY_FORM_NORMAL || finished != 0) {
        ruby_run_t = 0;
        ruby_run_speed = 0;
        ruby_run_aim_t = 0;
        ruby_run_hit_cd = 0;
        ruby_wall_nx = 0;
        ruby_wall_ny = 1;
        ruby_boost_t = -1;
        ruby_bounce_cd = 0;
        ruby_jump_skip = -1;
        ruby_bounce_vx = 0;
        ruby_bounce_vy = 0;
        ruby_override_on = 0;
        ruby_override_vx = 0;
        ruby_override_vy = 0;
        return;
    }
    if (ruby_run_t <= 0) {
        /* run over: clear the aim/bounce state too, so a stale aim stop
         * cannot keep the 90% absorb or a dead bounce velocity alive. */
        ruby_override_on = 0;
        ruby_override_vx = 0;
        ruby_override_vy = 0;
        ruby_run_aim_t = 0;
        ruby_boost_t = -1;
        ruby_bounce_cd = 0;
        ruby_jump_skip = -1;
        ruby_bounce_vx = 0;
        ruby_bounce_vy = 0;
        return;
    }
    ruby_run_t = tick_down(ruby_run_t);
    ruby_run_hit_cd = tick_down(ruby_run_hit_cd);
    ruby_bounce_cd = tick_down(ruby_bounce_cd);
    if (ruby_run_aim_t > 0) {
        /* brief stop before the wall bounce: joystick aims the launch. */
        ruby_override_on = 1;
        ruby_override_vx = 0;
        ruby_override_vy = 0;
        if (jm > 0.15) {
            ruby_run_dir_x = joy.dx / jm;
            ruby_run_dir_y = joy.dy / jm;
        }
        ruby_run_aim_t = tick_down(ruby_run_aim_t);
        if (ruby_run_aim_t <= 0) {
            double bx = ruby_run_dir_x, by = ruby_run_dir_y;
            double bl = sqrt(bx * bx + by * by);
            if (bl > 0.001) {
                bx = bx / bl;
                by = by / bl;
            }
            /* the joystick direction wins: jumping into an obstacle flies
             * forward over it; only an arena edge (which cannot be jumped
             * over) or a directionless launch escapes along the normal. */
            double dot = bx * ruby_wall_nx + by * ruby_wall_ny;
            if (dot < 0 && ruby_aim_idx >= 0) {
                ruby_jump_skip = 1;
            } else if (dot < 0.1) {
                bx = ruby_wall_nx;
                by = ruby_wall_ny;
            }
            double sp = joy_speed * CUBE_SPEED_MULT * 1.6335;
            ruby_bounce_vx = bx * sp;
            ruby_bounce_vy = by * sp;
            ruby_run_dir_x = bx;
            ruby_run_dir_y = by;
            ruby_boost_t = 0;
            ruby_bounce_cd = RUBY_BOUNCE_CD;
            /* every bounce also clips the enemy for a little damage. */
            if ((game_state == ST_SOLO || game_state == ST_BOSS) && enemy != NULL && enemy->hp > 0) {
                enemy_apply_damage(RUBY_BOUNCE_DAMAGE);
            }
            ability_snd(JUMP_SOUND);
        }
        return;
    }
    /* the joystick steers; without input the run keeps its direction. */
    if (jm > 0.15) {
        double want_a = atan2(joy.dy, joy.dx);
        double cur_a = atan2(ruby_run_dir_y, ruby_run_dir_x);
        double diff = want_a - cur_a;
        while (diff > pi) diff = diff - 2 * pi;
        while (diff < -pi) diff = diff + 2 * pi;
        double turn = clamp(diff, -6 * dt, 6 * dt);
        cur_a = cur_a + turn;
        ruby_run_dir_x = cos(cur_a);
        ruby_run_dir_y = sin(cur_a);
        player->angle = want_a;
    }
    /* speed smoothly rises to a genuinely fast run and stays there. */
    double settle = joy_speed * CUBE_SPEED_MULT * 1.785;
    if (ruby_run_speed < settle) {
        ruby_run_speed = fmin(settle, ruby_run_speed + joy_speed * CUBE_SPEED_MULT * 0.9 * dt);
    }
    /* after a bounce the run speed smoothly surges by 45% over 1.5
     * seconds, then eases back to the normal run speed. */
    double boost_f = 1.0;
    if (ruby_boost_t >= 0) {
        ruby_boost_t = ruby_boost_t + dt;
        if (ruby_boost_t < 1.5) {
            double u = ruby_boost_t / 1.5;
            boost_f = 1 + 0.45 * (u * u * (3 - 2 * u));
        } else if (ruby_boost_t < 2.25) {
            boost_f = 1.45 - 0.45 * ((ruby_boost_t - 1.5) / 0.75);
        } else {
            ruby_boost_t = -1;
        }
    }
    ruby_override_on = 1;
    ruby_override_vx = ruby_run_dir_x * ruby_run_speed * boost_f + ruby_bounce_vx;
    ruby_override_vy = ruby_run_dir_y * ruby_run_speed * boost_f + ruby_bounce_vy;
    {
        /* slide along a wall instead of pressing into it: drop the
         * into-wall velocity component while beside the wall. */
        double wnx = 0, wny = 0;
        if (ruby_jump_skip < 0 && ruby_near_wall(&wnx, &wny) == 1) {
            double into = ruby_override_vx * wnx + ruby_override_vy * wny;
            if (into < 0) {
                ruby_override_vx = ruby_override_vx - wnx * into;
                ruby_override_vy = ruby_override_vy - wny * into;
            }
        }
    }
    double bs = sqrt(ruby_bounce_vx * ruby_bounce_vx + ruby_bounce_vy * ruby_bounce_vy);
    if (bs > 0.01) {
        double k = 1 / (1 + dt * 6);
        ruby_bounce_vx = ruby_bounce_vx * k;
        ruby_bounce_vy = ruby_bounce_vy * k;
        if (bs * k < 5) {
            ruby_bounce_vx = 0;
            ruby_bounce_vy = 0;
        }
        if (bs * k < 50) {
            /* the jump flight is over: collisions apply again. */
            ruby_jump_skip = -1;
        }
    }
    /* riding over the enemy while running deals damage (repeatedly, on a
     * short cooldown, with a grace radius so fast passes still connect)
     * and shoves it aside; ruby keeps running straight through. */
    if ((game_state == ST_SOLO || game_state == ST_BOSS) && enemy != NULL && ruby_run_hit_cd <= 0 && enemy->hp > 0 &&
        dist(player->x, player->y, enemy->x, enemy->y) < player_half() + enemy_half() + 14) {
        double ex = enemy->x - player->x, ey = enemy->y - player->y;
        double el = sqrt(ex * ex + ey * ey);
        enemy_apply_damage(RUBY_RUN_HIT_DAMAGE);
        ruby_run_hit_cd = RUBY_RUN_HIT_CD;
        if (el > 0.001) {
            enemy->x = enemy->x + (ex / el) * 20;
            enemy->y = enemy->y + (ey / el) * 20;
        } else {
            enemy->x = enemy->x + ruby_run_dir_x * 20;
            enemy->y = enemy->y + ruby_run_dir_y * 20;
        }
        ability_snd(JUMP_SOUND);
    }
}

static void tick_second_super(void) {
    ruby_push_t = tick_down(ruby_push_t);
    double invis_was = ruby_invis_t > 0 ? 1 : 0;
    ruby_invis_t = tick_down(ruby_invis_t);
    tick_ruby_run();
    if (invis_was == 1 && ruby_invis_t <= 0 && game_state == ST_ONLINE) {
        net_publish_invis(0);
    }
    /* a ruby class switch lasts a fixed time, then returns to ruby. */
    if (ruby_switch_t > 0) {
        ruby_switch_t = tick_down(ruby_switch_t);
        if (ruby_switch_t <= 0) {
            player_class = CLASS_RUBY;
            ruby_switch_cls = 0;
            ruby_switch_from = 0;
            if (game_state == ST_ONLINE) net_publish_cls(CLASS_RUBY);
        }
    }
    /* stone form: heal first (so the final tick still counts), then tick the
     * transform timer and revert to normal ruby when it runs out. */
    if (player_class == CLASS_RUBY && finished == 0 && player->hp > 0) {
        if (ruby_form == RUBY_FORM_STONE) {
            double heal_dt = fmin(fmax(dt, 0), ruby_form_t > 0 ? ruby_form_t : dt);
            player->hp = clamp(player->hp + player->max_hp * (player_level >= 1 ? 0.16 : 0.14) * heal_dt / RUBY_FORM_TIME, 0, player->max_hp);
        }
        ruby_drain_t -= dt;
        while (ruby_drain_t <= 0 && player->hp > 0) {
            ruby_drain_t += 1;
            player->hp = clamp(player->hp - player->max_hp * 0.01,
                               ruby_form != RUBY_FORM_NORMAL ? 0.01 : 0, player->max_hp);
        }
        if (player->hp <= 0) { death_resolve_player(); return; }
    }
    /* transformed forms are permanent: they last until the player cycles
     * them with the stone/switch pad, there is no automatic revert. */
    /* ice form: any foe that touches the transformed ruby is frozen briefly. */
    if (ruby_form == RUBY_FORM_ICE && (game_state == ST_SOLO || game_state == ST_BOSS) &&
        enemy->hp > 0 && circle_hits_enemy(player->x, player->y, RUBY_ICE_CONTACT_RADIUS) == 1) {
        freeze_enemy(RUBY_ICE_FREEZE_TIME, 1.0);
    }

    super2_cd = tick_down(super2_cd);
    azum_revive_fx_t = tick_down(azum_revive_fx_t);
    izum_reroll_cd = tick_down(izum_reroll_cd);
    if (admin_cheat_nocd() == 1) {
        super2_cd = 0;
        izum_reroll_cd = 0;
    }
}

static double izum_borrowed_shield_active(void) {
    /* rerolling while the shield is raised must not cancel a shield which was
     * already cast.  its timer, not the currently displayed label, owns the
     * active effect. */
    return player_class == CLASS_IZUM && astra_parry_t > 0;
}

static void izum_start_back_dash(void) {
    quick_dash_dx = -cos(player->angle);
    quick_dash_dy = -sin(player->angle);
    quick_dash_t = quick_dash_time * 0.78;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    ability_snd(BACK_DASH_SOUND);
}

static void izum_start_overclock(void) {
    codecracker_super_t = codecracker_super_time;
    codecracker_touch_cd_left = 0;
    codecracker_reset_local_hits();
    ability_snd(OVERCLOCK_SOUND);
    ds_log("izum borrowed overclock");
}

static void izum_start_cancel_dash(void) {
    codecracker_super_t = 0;
    quick_dash_dx = cos(player->angle);
    quick_dash_dy = sin(player->angle);
    quick_dash_t = quick_dash_time * 0.62;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    ability_snd(CANCEL_SOUND);
}

static void izum_fire_first_ability(void) {
    /* a borrowed action must not start its cooldown while another movement or
     * grab lock would discard its effect. in particular, codecracker's cancel
     * dash shares the quick-dash movement path with these locked states. */
    if (player_class != CLASS_IZUM || finished != 0 || super_cd > 0 || player_stun > 0 || player_freeze > 0 ||
        player_grabbed() == 1 || quick_dash_t > 0 || dash_active > 0 || player_block == 1 || astra_state != 0 ||
        pthrow_t > 0 || plates_lock_me == 1 || astra_locked() == 1) {
        queued_super = 0;
        return;
    }
    if (punch_left > 0 || punch_cd > 0 || ultimate_visual_busy() == 1) {
        queued_super = 1;
        return;
    }
    queued_super = 0;
    punch_left = 0;
    punch->active = 0;
    punch->hit = 0;
    if (izum_first_ability == IZUM_BORROW_SNOW) {
        ability_snd(SNOWFLAKE_SOUND);
        start_snowflake_now();
    } else if (izum_first_ability == IZUM_BORROW_BACK) {
        izum_start_back_dash();
    } else if (izum_first_ability == IZUM_BORROW_TURRET) {
        ability_snd(STATION_SOUND);
        place_turret();
    } else if (izum_first_ability == IZUM_BORROW_BALL) {
        if (ball_fire() == 0) {
            return;
        }
    } else if (izum_first_ability == IZUM_BORROW_SHIELD) {
        start_astra_parry_now();
    } else if (izum_first_ability == IZUM_BORROW_STRIKE) {
        start_grab_now();
    } else if (izum_first_ability == IZUM_BORROW_OVERCLOCK) {
        izum_start_overclock();
    } else if (izum_first_ability == IZUM_BORROW_CANCEL) {
        /* match codecracker: cancel is an escape from an active overclock,
         * never a free extra dash by itself. */
        if (codecracker_super_active() == 0) {
            return;
        }
        izum_start_cancel_dash();
    } else {
        start_dash_now();
    }
    super_cd = admin_cheat_nocd() == 1 ? 0 : izum_ability_cd_time;
}

static void izum_reroll_first_ability(void) {
    if (player_class != CLASS_IZUM || finished != 0 || izum_reroll_cd > 0 || player_stun > 0 ||
        player_grabbed() == 1) return;
    /* choose uniformly from the other borrowed kits, so each reroll actually
     * replaces the first-pad action rather than sometimes looking unchanged. */
    int next = rand() % (IZUM_BORROW_COUNT - 1);
    if (next >= (int)izum_first_ability) next++;
    izum_first_ability = next;
    izum_reroll_cd = admin_cheat_nocd() == 1 ? 0 : izum_reroll_cd_time;
    super2_cd = izum_reroll_cd;
    queued_super = 0;
    ability_snd(current_skin() == SKIN_SPECIAL ? "void_reroll.wav" : REROLL_SOUND);
    ds_log("izum rerolled first ability to %s", izum_borrowed_label());
}

/* a backward escape uses the already collision-safe quick-dash path, but is
 * longer and has its own cooldown: it is santa's second super, not the
 * universal quick dash. */
static void start_santa_back_dash(void) {
    if (player_class != CLASS_SANTA || finished != 0 || super2_cd > 0 || quick_dash_t > 0 || player_stun > 0 ||
        player_freeze > 0 || player_grabbed() == 1 || plates_lock_me == 1 || astra_locked() == 1 || player_block == 1) {
        return;
    }
    quick_dash_dx = -cos(player->angle);
    quick_dash_dy = -sin(player->angle);
    quick_dash_t = quick_dash_time * SANTA_BACK_DASH_SCALE;
    santa_back_active = 1; santa_back_hit = 0;
    dash_x0 = player->x; dash_y0 = player->y;
    dash_dx = quick_dash_dx; dash_dy = quick_dash_dy;
    dash_seq = floor(dash_seq) + 1; dash_pub = 0;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    super2_cd = admin_cheat_nocd() == 1 ? 0 : super_cd_time;
    punch->active = 0;
    punch->hit = 0;
    punch_left = 0;
    queued_punch = 0;
    ability_snd(BACK_DASH_SOUND);
}

/* codecracker may cut the overclock short in exchange for a compact escape.
 * the full overclock cooldown starts immediately, preventing a free cancel. */
static void codecracker_cancel_overclock_dash(void) {
    if (player_class != CLASS_CODECRACKER || codecracker_super_active() == 0 || finished != 0 || quick_dash_t > 0 ||
        player_stun > 0 || player_freeze > 0 || player_grabbed() == 1 || astra_locked() == 1) {
        return;
    }
    codecracker_super_t = 0;
    super_cd = admin_cheat_nocd() == 1 ? 0 : codecracker_super_cd_for(player_level);
    quick_dash_dx = cos(player->angle);
    quick_dash_dy = sin(player->angle);
    quick_dash_t = quick_dash_time * 0.62;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    punch->active = 0;
    punch->hit = 0;
    punch_left = 0;
    queued_punch = 0;
    ability_snd(current_skin() == SKIN_PUPPET ? "puppet_strings.wav" : CANCEL_SOUND);
}

/* the second pad is always a specific action for the active class.  it never
 * changes the meaning of the first pad, so astra's shield remains visible
 * while its separate strike becomes available after a successful parry. */
static void fire_super2(void) {
    if (boss_is_santa_dodge() == 1) {
        return;
    }
    if (player_class == CLASS_RUBY) {
        if (ruby_allowed() != 1 || finished != 0 || super2_cd > 0 || player_stun > 0 ||
            player_freeze > 0 || player_grabbed() == 1) return;
        super2_cd = admin_cheat_nocd() == 1 ? 0 : (player_level >= 4 ? 4 : 5);
        player->hp = clamp(player->hp - player->max_hp * (player_level >= 2 ? 0.06 : 0.08), ruby_form != RUBY_FORM_NORMAL ? 0.01 : 0, player->max_hp);
        if (player->hp <= 0) { death_resolve_player(); return; }
        /* ruby push: a forward blast that knocks foes and deflects projectiles
         * back along the facing direction. */
        ruby_push_x = player->x; ruby_push_y = player->y;
        ruby_push_dx = cos(player->angle); ruby_push_dy = sin(player->angle);
        ruby_push_t = RUBY_PUSH_BOX_TIME;
        if (game_state == ST_SOLO || game_state == ST_BOSS) ruby_deflect_projectiles(ruby_push_x, ruby_push_y);
        if (game_state == ST_ONLINE) {
            /* fractional sequence marks a ruby push, not a normal punch. */
            punch->active = 0; punch_left = 0;
            punch->x = player->x; punch->y = player->y;
            punch->dx = cos(player->angle); punch->dy = sin(player->angle);
            punch->shot = floor(punch->shot) + 1.5;
        } else if ((game_state == ST_SOLO || game_state == ST_BOSS) && enemy->hp > 0 &&
                   circle_hits_enemy(ruby_push_x, ruby_push_y, RUBY_PUSH_RADIUS) == 1 &&
                   ice_segment_hits(ruby_push_x, ruby_push_y, enemy->x, enemy->y, 0) == 0) {
            double parried = (class_is_astra(enemy_class) == 1 || enemy_class == CLASS_IZUM) && egrab_parry_t > 0;
            double killed = enemy_apply_damage_at(RUBY_PUSH_DAMAGE, ruby_push_x, ruby_push_y);
            if (!parried && !killed && enemy_revive_prot <= 0) {
                punch_knockback_enemy(enemy->x - player->x, enemy->y - player->y);
                enemy_push_distance = RUBY_PUSH_DISTANCE;
            }
        }
        return;
    }

    if (player_class == CLASS_IZUM) {
        izum_reroll_first_ability();
        return;
    }
    if (player_class == CLASS_AZUM) {
        azum_activate_second_life();
        return;
    }
    if (player_class == CLASS_SANTA) {
        start_santa_back_dash();
        return;
    }
    if (player_class == CLASS_EBUC) {
        ball_fire();
        return;
    }
    if (class_is_astra(player_class) == 1) {
        if (astra_state == 0 && astra_grab_ready_t > 0 && player_stun <= 0 && player_grabbed() == 0) {
            start_grab_now();
        }
        return;
    }
    if (player_class == CLASS_CODECRACKER) {
        codecracker_cancel_overclock_dash();
    }
}

/* ruby's crash ability: instantly ends the game. online it first publishes the
 * crash to the room so every peer learns it through the server, then this
 * client exits locally. solo and boss modes exit immediately. */
static void fire_super3(void) {
    if (boss_is_santa_dodge() == 1) {
        return;
    }
    if (player_class != CLASS_RUBY || ruby_allowed() != 1 || finished != 0 ||
        player_stun > 0 || player_freeze > 0 || player_grabbed() == 1) {
        return;
    }
    if (game_state == ST_ONLINE) {
        /* tell everyone on the server first, then take this client down. */
        net_publish_crash(1);
    }
    ds_request_game_exit();
}

/* ruby transformation cycle shared by the stone pad and the switch pad:
 * normal ruby -> stone -> ice -> normal ruby. each non-normal form lasts
 * ruby_form_time seconds, then reverts automatically. offline the pads
 * have no cooldown so successive presses cycle immediately; online rooms
 * keep the level cooldown. */
static void ruby_cycle_form(void) {
    if (player_class != CLASS_RUBY || ruby_allowed() != 1 || finished != 0 ||
        (ruby_offline_mode() == 0 && super_cd > 0) ||
        player_stun > 0 || player_freeze > 0 || player_grabbed() == 1 || quick_dash_t > 0) {
        return;
    }
    double next_form = RUBY_FORM_NORMAL;
    if (ruby_form == RUBY_FORM_NORMAL) next_form = RUBY_FORM_STONE;
    else if (ruby_form == RUBY_FORM_STONE) next_form = RUBY_FORM_ICE;
    else next_form = RUBY_FORM_NORMAL;
    ruby_form = next_form;
    ruby_form_t = (next_form == RUBY_FORM_NORMAL) ? 0 : RUBY_FORM_TIME;
    if (next_form == RUBY_FORM_STONE) {
        /* like every arena wall block: random width and height each time. */
        ruby_block_rx = 25 + rand() % 56;
        ruby_block_ry = 25 + rand() % 56;
    } else if (next_form == RUBY_FORM_ICE) {
        /* an exact copy of an arena ice block. */
        ruby_block_r = ICE_HALF;
    }
    punch_lunge_left = 0;
    player_vel_reset();
    if (game_state == ST_ONLINE) net_publish_form(next_form);
    super_cd = ruby_offline_mode() == 1 || admin_cheat_nocd() == 1 ? 0 : (player_level >= 3 ? 10 : 12);
    ruby_run_aim_t = 0;
    ruby_run_speed = 0;
    ruby_bounce_vx = 0;
    ruby_bounce_vy = 0;
    ruby_override_on = 0;
    ruby_override_vx = 0;
    ruby_override_vy = 0;
    ruby_run_t = 0;
    ruby_run_hit_cd = 0;
    ruby_wall_nx = 0;
    ruby_wall_ny = 1;
    ruby_boost_t = -1;
    ruby_bounce_cd = 0;
    ruby_jump_skip = -1;
}

/* ruby switch pad: the same transformation cycle - first press stone,
 * second ice, third back to normal ruby. */
static void fire_super4(void) {
    if (boss_is_santa_dodge() == 1) {
        return;
    }
    ruby_cycle_form();
}

/* ruby invisibility: vanish from foes for a few seconds. published to the room
 * so remote fighters stop targeting and rendering the hidden ruby. */
static void fire_super5(void) {
    if (boss_is_santa_dodge() == 1) {
        return;
    }
    if (player_class != CLASS_RUBY || ruby_allowed() != 1 || finished != 0 ||
        player_stun > 0 || player_freeze > 0 || player_grabbed() == 1 || ruby_invis_t > 0) {
        return;
    }
    ruby_invis_t = RUBY_INVIS_TIME;
    if (game_state == ST_ONLINE) net_publish_invis(1);
    ability_snd(PUNCH_SOUND);
    ds_log("ruby became invisible");
}
