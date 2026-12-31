static void draw_candies(void) {
    if (candies_on() == 0) {
        return;
    }
    double i = 0;
    double cp = 0;
    double p = 0;
    double a = 0;
    double hw = 0;
    while (i < candy_count) {
        cp = arr_get(candy_pick, i);
        if (cp > 0) {
        } else {
            p = clamp(arr_get(candy_t, i) / candy_pop_time, 0, 1);
            a = 1 - (1 - p) * (1 - p);
            if (a > 0.02) {
                double ang = arr_get(candy_ang, i);
                double cx = arr_get(candy_x, i);
                double cy = arr_get(candy_y, i);
                hw = 25 * candy_scale;
                if (candy_tex_ok == 1) {
                    tex_alpha(cx - hw, cy - hw, CANDY_TEX, ang, candy_scale, a);
                } else {
                    circle(cx, cy, hw, (((unsigned)(int)floor(a * 254) + 1u) << 24) | 0x00FF4081);
                }
            }
        }
        i = i + 1;
    }
}

static void draw_status_aura(double x, double y, double size, double rgb, double rim, double a) {
    if (a <= 0) {
        return;
    }
    double fill = floor(a * 255 * 0.3);
    if (fill <= 0) {
        return;
    }
    double half = size + 14;
    circle(x, y, half, (((unsigned)(int)fill) << 24) | ((unsigned)(int)rgb));
    double ring_a = floor(a * 255 * 0.7);
    if (ring_a >= 1) {
        ring(x, y, half, 2, (((unsigned)(int)ring_a) << 24) | ((unsigned)(int)rim));
    }
}

static void draw_remote_snow(void) {
    double s = 0;
    /* remote snowballs disappear during the kill animation, like all other
     * snowflakes/snowballs: the death sequence owns the frame. */
    if (death_active() == 1) {
        return;
    }
    while (s < max_players) {
        double b = s * snow_fields;
        if (arr_get(remote_snow, b + 1) == 1) {
            double x = arr_get(remote_snow, b + 3);
            double y = arr_get(remote_snow, b + 4);
            double t = arr_get(remote_snow, b + 2);
            double sc = snow_scale_for(arr_get(remote_snow, b));
            double hw = 16 * sc;
            tex(x - hw, y - hw, SNOWFLAKE_TEX, t * 3, 0.5 * sc);
        }
        if (arr_get(remote_snow, b + 5) > 0) {
            draw_boom_at(arr_get(remote_snow, b + 6), arr_get(remote_snow, b + 7), arr_get(remote_snow, b + 5));
        }
        s = s + 1;
    }
}

static void finish_game(double result) {
    finished = result;
    /* freeze and clear attack state before drawing the result. in particular,
     * hitbox alpha must not survive the death-animation pause. */
    aim_a = 0;
    enemy_punch_a = 0;
    dash_box_a = 0;
    edash_box_a = 0;
    astra_box_a = 0;
    egrab_box_a = 0;
    snow_ball_a = 0;
    snow_boom_a = 0;
    esnow_ball_a = 0;
    esnow_boom_a = 0;
    universe_box_a = 0;
    universe_fx_a = 0;
    punch->active = 0;
    punch->hit = 0;
    punch_left = 0;
    punch_lunge_left = 0;
    punch_lunge_total = 0;
    astra_punch_t = 0;
    astra_parry_hit_t = 0;
    astra_parry_hit_fresh = 0;
    astra_state = 0;
    astra_t = 0;
    astra_hits_done = 0;
    astra_caught = 0;
    pthrow_t = 0;
    enemy_throw_t = 0;
    drop_joy();
    gift->active = 0;
    boom_t = 0;
    dash_active = 0;
    dash_windup_t = 0;
    dash_t = 0;
    dash_hit = 0;
    dash_pub = 0;
    quick_dash_t = 0;
    quick_dash_boost_t = 0;
    quick_dash_cd = 0;
    enemy_gift->active = 0;
    enemy_boom_t = 0;
    enemy_dash_active = 0;
    enemy_dash_windup_t = 0;
    enemy_dash_t = 0;
    enemy_dash_hit = 0;
    enemy_quick_dash_t = 0;
    enemy_quick_dash_cd = 0;
    enemy_quick_dash_boost_t = 0;
    enemy_quick_dash_boost_suppressed = 0;
    enemy->state = 0;
    enemy->state_time = 0;
    enemy->hit = 0;
    enemy_super_kind = 0;
    enemy_grab_clear();
    /* clear codecracker trails, azum revive bursts, dust, motion ghosts,
     * status auras, shields and turret explosions immediately on win/loss. */
    codecracker_super_t = 0;
    enemy_codecracker_t = 0;
    codecracker_touch_cd_left = 0;
    enemy_codecracker_touch_cd = 0;
    codecracker_reset_hits();
    azum_revive_fx_t = 0;
    revive_prot = 0;
    enemy_revive_prot = 0;
    mb_ok = 0;
    mb_dx = 0;
    mb_dy = 0;
    mb_edx = 0;
    mb_edy = 0;
    player_freeze = 0;
    player_freeze_slow = 1;
    player_santa_slow = 0;
    pfreeze_a = 0;
    player_poison = 0;
    player_poison_tick = 0;
    player_poison_damage = 0;
    ppoison_a = 0;
    player_stun = 0;
    pstun_a = 0;
    player_hurt_a = 0;
    enemy->freeze = 0;
    enemy->freeze_slow = 1;
    freeze_a = 0;
    enemy->poison = 0;
    enemy->poison_tick = 0;
    enemy->poison_damage = 0;
    poison_a = 0;
    enemy->stun = 0;
    stun_a = 0;
    player_block = 0;
    block_success_t = 0;
    astra_parry_t = 0;
    astra_parry_blocked = 0;
    astra_strike_unlock_t = 0;
    astra_grab_ready_t = 0;
    egrab_state = 0;
    egrab_t = 0;
    egrab_parry_t = 0;
    if (dust) {
        double di = 0;
        while (di < dust_max) {
            if (di * dust_fields + 4 < arr_len(dust)) {
                arr_set(dust, di * dust_fields + 4, 0);
            }
            di = di + 1;
        }
    }
    if (station_boom_xs) arr_clear(station_boom_xs);
    if (station_boom_ys) arr_clear(station_boom_ys);
    if (station_boom_ts) arr_clear(station_boom_ts);
    boss_clear_after_finish();
    ball_clear_after_finish();
    christmas_clear_after_finish();
    turret_heal_t = 0;
    universe_active = 0;
    keyboard_hide();
    double i = 0;
    while (i < max_players) {
        double sb = i * snow_fields;
        arr_set(remote_snow, sb, 0);
        arr_set(remote_snow, sb + 1, 0);
        arr_set(remote_snow, sb + 5, 0);
        double tb = i * station_fields;
        double k = 0;
        while (k < turret_max) {
            arr_set(remote_station, tb + 1 + k * 5, 0);
            arr_set(rstation_box_a, i * turret_max + k, 0);
            k = k + 1;
        }
        double ub = i * universe_fields;
        arr_set(remote_universe, ub, 0);
        arr_set(remote_universe, ub + 1, 0);
        remote_dash_set(i, DASH_GEN, 0);
        remote_dash_set(i, DASH_ACTIVE, 0);
        remote_grab_set(i, GRAB_ACTIVE, 0);
        remote_grab_set(i, GRAB_T, 0);
        clear_remote_punch(i);
        arr_set(rpunch_a, i, 0);
        arr_set(rdash_box_a, i, 0);
        arr_set(rgrab_box_a, i, 0);
        arr_set(rsnow_ball_a, i, 0);
        arr_set(rsnow_boom_a, i, 0);
        arr_set(runiverse_box_a, i, 0);
        arr_set(runiverse_fx_a, i, 0);
        i = i + 1;
    }
    double local_turret = 0;
    while (local_turret < turret_max) {
        arr_set(turret_box_a, local_turret, 0);
        arr_set(enemy_turret_box_a, local_turret, 0);
        local_turret = local_turret + 1;
    }
    if (game_state == ST_ONLINE && net_slot() >= 0) {
        push_self();
    }
    if ((result == 1 || result == 2) && cups_awarded == 0) {
        cups_awarded = 1;
        /* wins and losses both advance only the character used in this fight.
         * cups_awarded is the shared one-shot guard for local and online play. */
        award_class_rank_xp(player_class);
        award_battle_result(result);
    }
}

static void award_battle_result(double result) {
    int online = (game_state == ST_ONLINE);
    if (result == 1) {
        if (admin_cups_allowed() == 0) {
            ds_log("win: no cups, a cheat was used in this battle");
            return;
        }
        if (online == 0) {
            cups = cups + cup_win;
        } else if (event_mode == 6) {
            cups = cups + 35;
        }
        if (candies_on() == 1 && candy_awards_allowed() == 1) {
            candies = candies + candy_win;
        }
        if (bpass_allowed() == 1) {
            bp_xp = bp_xp + 10;
        }
        wheel_award_win();
        save_progress();
        grant_achievement(ACH_FIRST_WIN);
        if (player->hp >= player->max_hp && player_was_hit == 0) {
            grant_achievement(ACH_LAST_HP);
        }
        if (online == 1 && event_mode == 6) {
            ds_log("win: weak-hit plate event, +35 cups +%g candies", candy_win);
        } else if (online == 1) {
            ds_log("win: online battle, cups unchanged (+%g candies)", candy_win);
        } else {
            ds_log("win +%g cups +%g candies", cup_win, candy_win);
        }
        return;
    }
    if (admin_cups_allowed() == 0) {
        ds_log("lose: no cups taken away, a cheat was used in this battle");
        return;
    }
    if (game_state == ST_BOSS && boss_level == 1) {
        ds_log("lose: Brute boss battle, cups unchanged");
        return;
    }
    if (online == 1) {
        ds_log("lose: online battle, cups unchanged");
        return;
    }
    cups = cups - cup_lose;
    if (cups < 0) {
        cups = 0;
    }
    save_progress();
    ds_log("lose -%g cups", cup_lose);
}

static void draw_punch_box(double x, double y, double dx, double dy, double reach, double width, double alpha) {
    draw_hit_strip(x, y, dx, dy, punch_forward_offset, punch_forward_offset + reach, width / 2, alpha);
}

static void draw_field(void) { rect(0, 0, screen_w, screen_h, 0x33000000); }

static double player_punching_now(void) {
    if (punch_left > 0 || dash_active > 0 || astra_punch_t > 0 || astra_parry_hit_t > 0) {
        return 1;
    }
    return 0;
}

static double player_visual_punching(void) {
    /* generic punch and dash poses apply to classes that own those actions.
     * astra's dedicated counterattack keeps its own pose below. */
    if (punch_left > 0 || dash_active > 0) {
        return 1;
    }
    /* the active parry uses astra's block sprite. once the player launches
     * the unlocked counterattack, switch to the real punch sprite instead of
     * continuing to attack with the block animation. */
    if (astra_parry_hit_t > 0) {
        return 1;
    }
    if (class_is_astra(player_class) == 1 && astra_parry_active() == 1) {
        return 2;
    }
    return player_punching_now();
}

static void draw_player_shadow_layer(void) {
    double sh = death_active() == 1 ? 0 : astra_strike_shift(astra_state != 0, astra_t);
    double pang = player->angle;
    double px = player->x + cos(pang) * sh;
    double py = player->y + sin(pang) * sh;
    double alpha = death_fade_of(FLOOK_ME) * death_killer_fade_of(FLOOK_ME);
    if (ruby_offline_invisible() == 1) alpha = alpha * 0.12;
    death_collapse_pose(FLOOK_ME, &px, &py, &pang);
    if (santa_back_active && quick_dash_t > 0)
        pang += (1 - quick_dash_t / (quick_dash_time * SANTA_BACK_DASH_SCALE)) * 4 * pi;
    pang = fighter_loutka_draw_angle(FLOOK_ME, fighter_look_of(FLOOK_ME), pang);
    /* a transformed ruby is a block: its shadow is drawn with the block
     * itself, so there is no fighter shadow here. */
    if (player_class == CLASS_RUBY && ruby_form != RUBY_FORM_NORMAL && death_active() == 0) {
        return;
    }
    draw_fighter_shadow(px, py, pang, fighter_look_of(FLOOK_ME),
                        fighter_pose_of(FLOOK_ME, death_strike_pose(FLOOK_ME, player_visual_punching())), alpha);
}

static void draw_player_hitbox_layer(void) {
    if (show_hitboxes == 0 || death_active() == 1) {
        return;
    }
    if (aim_a > 0) {
        draw_punch_box(punch->x, punch->y, punch->dx, punch->dy, punch_reach, punch_width, aim_a);
    }
    if (ruby_push_t > 0 && player_class == CLASS_RUBY) {
        draw_hit_circle(ruby_push_x, ruby_push_y, RUBY_PUSH_RADIUS, 1);
    }
}

static void draw_guard(double x, double y, double angle, double on, double scale) {
    (void)angle;
    if (on <= 0) {
        return;
    }
    double r = 25 * cube_scale * scale * 1.75;
    circle(x, y, r, 0x2E4FC3F7);
    ring(x, y, r, clamp(r * 0.13, 3, 5), 0xCC4FC3F7);
}

static double player_purple_guard_visible(void) {
    /* astra's parry hit is communicated by her sprite, not a purple aura. */
    if (class_is_astra(player_class) == 1) {
        return 0;
    }
    /* keep the borrowed shield's ring hidden during its own hit pose too. */
    return astra_parry_hit_t > 0 ? 0 : astra_parry_active();
}

static void draw_purple_guard(double x, double y, double on, double scale) {
    if (on <= 0) {
        return;
    }
    double r = 25 * cube_scale * scale * 1.75 * 0.90;
    circle(x, y, r, 0x38B35CFF);
    ring(x, y, r, clamp(r * 0.13, 3, 5), 0xD8B35CFF);
}

/* one arena block centred on x,y, exactly like the themed arena obstacles:
 * stone is a random-size arena wall block (rolled width and height), ice is
 * an exact copy of a winter arena ice block (frosted glass in ultra winter
 * graphics). */
static void draw_ruby_form_block(double x, double y, double form, double alpha) {
    if (form == RUBY_FORM_STONE) {
        double rx = ruby_block_rx >= 1 ? ruby_block_rx : 40;
        double ry = ruby_block_ry >= 1 ? ruby_block_ry : 40;
        double w = rx * 2, h = ry * 2;
        double bx = x - rx, by = y - ry;
        double radius = fmin(14, fmin(w, h) / 2);
        draw_block_shadow(x, y, rx, ry, radius, alpha);
        unsigned base_a = (unsigned)(int)(255.0 * alpha + 0.5);
        roundrect(bx, by, w, h, radius, (base_a << 24) | 0x9AA8ADu);
        if (alpha >= 0.99) {
            tex_region_round(bx, by, SNOW_TEX, 0, 1, 0, 0, w, h, 0, 0, radius);
        }
        roundrect(bx, by, w, h, radius, ((unsigned)(int)(0.40 * alpha * 255.0 + 0.5) << 24) | 0x000000u);
        roundrect_sunlight(bx, by, w, h, radius, 0.85 * alpha);
        return;
    }
    double r = ruby_block_r >= 1 ? ruby_block_r : ICE_HALF;
    draw_block_shadow(x, y, r, r, 10, alpha);
    unsigned a = (unsigned)(int)(0.42 * alpha * 255.0 + 0.5);
    unsigned edge = (unsigned)(int)(0.85 * alpha * 255.0 + 0.5);
    if (ultra_graphics == 1 && winter_theme_on() == 1) {
        double d = r * 2;
        double x0 = x - r, y0 = y - r;
        unsigned blur_outer = (unsigned)(int)(0.16 * alpha * 255.0 + 0.5);
        unsigned blur_mid = (unsigned)(int)(0.24 * alpha * 255.0 + 0.5);
        unsigned frost = (unsigned)(int)(0.34 * alpha * 255.0 + 0.5);
        unsigned sheen = (unsigned)(int)(0.26 * alpha * 255.0 + 0.5);
        if (blur_outer > 0) {
            roundrect(x0 - 6, y0 - 6, d + 12, d + 12, 14, (blur_outer << 24) | 0xDDEEFFu);
        }
        if (blur_mid > 0) {
            roundrect(x0 - 3, y0 - 3, d + 6, d + 6, 12, (blur_mid << 24) | 0xC8E4F8u);
        }
        if (frost > 0) {
            roundrect(x0, y0, d, d, 10, (frost << 24) | 0xEAF6FFu);
        }
        roundrect(x0, y0, d, d, 10, (a << 24) | 0x9BD8F7u);
        roundrect(x0 + 4, y0 + 4, d - 8, d * 0.42, 7, (sheen << 24) | 0xFFFFFFu);
        roundrect_sunlight(x0, y0, d, d, 10, 0.95 * alpha);
        roundrect_outline(x0, y0, d, d, 10, 3, (edge << 24) | 0xE8F6FFu);
        return;
    }
    roundrect(x - r, y - r, r * 2, r * 2, 10, (a << 24) | 0x9BD8F7u);
    roundrect_sunlight(x - r, y - r, r * 2, r * 2, 10, 0.95 * alpha);
    roundrect_outline(x - r, y - r, r * 2, r * 2, 10, 3, (edge << 24) | 0xE8F6FFu);
}

static void draw_player_body_layer(void) {
    double punching = fighter_pose_of(FLOOK_ME, death_strike_pose(FLOOK_ME, player_visual_punching()));
    double look = fighter_look_of(FLOOK_ME);
    double sh = death_active() == 1 ? 0 : astra_strike_shift(astra_state != 0, astra_t);
    double pang = player->angle;
    double px = player->x + cos(pang) * sh;
    double py = player->y + sin(pang) * sh;
    double alpha = death_fade_of(FLOOK_ME) * death_killer_fade_of(FLOOK_ME);
    /* offline invisibility fades the local ruby, like a remote one online. */
    if (ruby_offline_invisible() == 1) alpha = alpha * 0.12;
    death_collapse_pose(FLOOK_ME, &px, &py, &pang);
    if (santa_back_active && quick_dash_t > 0)
        pang += (1 - quick_dash_t / (quick_dash_time * SANTA_BACK_DASH_SCALE)) * 4 * pi;
    double draw_angle = fighter_loutka_draw_angle(FLOOK_ME, look, pang);
    /* stone/ice transformation replaces the fighter entirely in the local
     * view: no character sprite, tint or dash trail - only the arena-material
     * block, sized to cover the whole rotated sprite silhouette. */
    double block_form = player_class == CLASS_RUBY && ruby_form != RUBY_FORM_NORMAL &&
                        death_active() == 0 ? 1 : 0;
    if (block_form == 0) {
        if (look != LOOK_NONE && alpha >= 1) {
            draw_motion_ghosts(px, py, mb_dx, mb_dy, fighter_sprite_half(player_scale),
                               fighter_sprite_scale(player_scale), look_tex(look, punching), sprite_a(draw_angle));
        }
        if (((dash_active > 0 && dash_windup_t <= 0 && death_active() == 0) ||
             death_local_dash_trail_visible() == 1) && look != LOOK_NONE && alpha >= 1) {
            draw_dash_cube_trail(px, py, pang, look, punching, player_scale);
        }
        draw_fighter_body_stretched(px, py, draw_angle, look, punching, alpha, punch_visual_stretch());
        double self_tint = player_class == CLASS_RUBY
            ? (ruby_form == RUBY_FORM_STONE ? 0x70A0A0A0
               : ruby_form == RUBY_FORM_ICE ? 0x70A0C8FF : 0x70D82040)
            : codecracker_tint_local();
        double run_bright = 0;
        if (player_class == CLASS_RUBY && ruby_form == RUBY_FORM_NORMAL && ruby_run_t > 0) {
            double gnx = 0, gny = 0;
            if (ruby_near_wall(&gnx, &gny) == 1)
                run_bright = 1;
        }
        if (run_bright == 1) {
            /* beside a wall the running ruby glows brighter: no darkening
             * self tint, plus a soft oversized white halo. the tint alpha
             * byte stays below 0x80 because draw_fighter_tint casts
             * through (int), which saturates above that. */
            draw_fighter_tint(px, py, draw_angle, look, punching, player_scale * 1.15,
                              death_tint_alpha(0x3FFFFFFF, alpha));
        } else {
            draw_fighter_tint(px, py, draw_angle, look, punching, player_scale,
                              death_tint_alpha(self_tint, alpha));
        }
    }
    /* a hidden or transformed ruby shows no guard rings. */
    double guard_alpha = ruby_offline_invisible() == 1 || block_form == 1 ? 0 : alpha;
    draw_guard(player->x, player->y, player->angle, player_block * guard_alpha, player_scale);
    draw_purple_guard(player->x, player->y, player_purple_guard_visible() * guard_alpha, player_scale);
    if (block_form == 1) {
        /* stone wears the random-size arena wall block, ice the winter block. */
        draw_ruby_form_block(player->x, player->y, ruby_form, alpha);
    }
}

static double enemy_pale_tint(void) {
    return (enemy_class == CLASS_CODECRACKER || enemy_codecracker_overclock_active() == 1) ? codecracker_tint() : 0;
}

static double enemy_punching_now(void) {
    if (enemy->state == 2 || enemy_dash_active > 0 || enemy_quick_dash_t > 0) {
        return 1;
    }
    if (enemy_grab_punching() == 1) {
        return 1;
    }
    return 0;
}

static double enemy_visual_punching(void) {
    if (enemy->state == 2 || enemy_dash_active > 0 || enemy_quick_dash_t > 0) {
        return 1;
    }
    if (class_is_astra(enemy_class) == 1 && egrab_parry_t > 0) {
        return 2;
    }
    /* bot counterattacks use the punch sprite, matching the local astra. */
    if (class_is_astra(enemy_class) == 1 && enemy_grab_punching() == 1) {
        return 1;
    }
    return enemy_punching_now();
}

static void draw_enemy_shadow(void) {
    double ehw = fighter_sprite_half(enemy_scale);
    double es = fighter_sprite_scale(enemy_scale);
    double look = fighter_look_of(FLOOK_BOT);
    double esh = death_active() == 1 ? 0 : astra_strike_shift(egrab_state != 0, egrab_t);
    double eang = enemy->angle;
    double ex = enemy->x + cos(eang) * esh;
    double ey = enemy->y + sin(eang) * esh;
    double alpha = death_fade_of(FLOOK_BOT) * death_killer_fade_of(FLOOK_BOT);
    death_collapse_pose(FLOOK_BOT, &ex, &ey, &eang);
    if (enemy_santa_back_active && enemy_quick_dash_t > 0)
        eang += (1 - enemy_quick_dash_t / (quick_dash_time * SANTA_BACK_DASH_SCALE)) * 4 * pi;
    eang = fighter_loutka_draw_angle(FLOOK_BOT, look, eang);
    double sx = ex - shadow_off;
    double sy = ey + shadow_off;
    if (look == LOOK_NONE) {
        draw_shadow_blur_circle(sx, sy, ehw, shadow_alpha * 2.5 * clamp(alpha, 0, 1), ehw * 0.07);
        return;
    }
    draw_shadow_blur_tex(sx, sy, ehw, es,
                         look_tex(look, fighter_pose_of(FLOOK_BOT, death_strike_pose(FLOOK_BOT, enemy_visual_punching()))),
                         sprite_a(eang), shadow_alpha * 2.5 * clamp(alpha, 0, 1), ehw * 0.07);
}

static void draw_enemy_hitbox(void) {
    if (show_hitboxes == 0 || death_active() == 1) {
        return;
    }
    if (enemy_punch_a > 0) {
        draw_punch_box(enemy_punch_x, enemy_punch_y, enemy_punch_dx, enemy_punch_dy, enemy_punch_reach,
                       enemy_punch_width, enemy_punch_a);
    }
}

/* a short straight-line estimate from currently observed motion, not a
 * promise of the bot's next decision or a remote player's future input. */
static double enemy_path_endpoint(double x, double y, double vx, double vy, double half,
                                  double *out_x, double *out_y) {
    double speed = sqrt(vx * vx + vy * vy);
    if (!isfinite(speed) || speed < 8 || !isfinite(x) || !isfinite(y)) return 0;
    double distance = clamp(speed * 0.35, 45, 160);
    *out_x = clamp(x + vx / speed * distance, half, battle_world_w() - half);
    *out_y = clamp(y + vy / speed * distance, half, battle_world_h() - half);
    if (game_state == ST_SOLO) {
        double sx=x, sy=y;
        ice_move_enemy_body(&sx, &sy, half, *out_x, *out_y);
        *out_x=sx; *out_y=sy;
    }
    return dist(x, y, *out_x, *out_y) >= 5 ? 1 : 0;
}

static void draw_enemy_path(double x, double y, double vx, double vy, double half) {
    double tx, ty;
    if (admin_cheat_enemy_path() != 1 || finished != 0 || death_active() == 1 ||
        enemy_path_endpoint(x, y, vx, vy, half, &tx, &ty) == 0) return;
    double length = dist(x, y, tx, ty), ux = (tx-x)/length, uy = (ty-y)/length;
    double start = fmin(half + 6, length * 0.5);
    uint32_t col = 0xE0FFD35Au;
    line(x+ux*start, y+uy*start, tx, ty, 3, col);
    line(tx, ty, tx-ux*12-uy*7, ty-uy*12+ux*7, 3, col);
    line(tx, ty, tx-ux*12+uy*7, ty-uy*12-ux*7, 3, col);
}

static void draw_solo_enemy_path(void) {
    double vx=enemy->mvx, vy=enemy->mvy;
    if (enemy_dash_active > 0) {
        vx=enemy_dash_dx*azum_dash_speed; vy=enemy_dash_dy*azum_dash_speed;
    } else if (enemy_quick_dash_t > 0) {
        vx=enemy_quick_dash_dx*quick_dash_speed; vy=enemy_quick_dash_dy*quick_dash_speed;
    }
    if (enemy->hp > 0) draw_enemy_path(enemy->x, enemy->y, vx, vy, enemy_half());
}

static void draw_enemy_body(void) {
    double ehw = fighter_sprite_half(enemy_scale);
    double es = fighter_sprite_scale(enemy_scale);
    double enemy_stretch = 0;
    if (death_active() == 0 && enemy->state == 2 && enemy_punch_time > 0.001) {
        enemy_stretch = punch_visual_stretch_for(0, 1 - enemy->state_time / enemy_punch_time);
    }
    double enemy_cross_scale = es * (1 - enemy_stretch * 0.28);
    double enemy_forward_scale = es * (1 + enemy_stretch);
    double enemy_half_x = 25 * enemy_cross_scale;
    double enemy_half_y = 25 * enemy_forward_scale;
    double punching = fighter_pose_of(FLOOK_BOT, death_strike_pose(FLOOK_BOT, enemy_visual_punching()));
    double look = fighter_look_of(FLOOK_BOT);
    double esh = death_active() == 1 ? 0 : astra_strike_shift(egrab_state != 0, egrab_t);
    double eang = enemy->angle;
    double ex = enemy->x + cos(eang) * esh;
    double ey = enemy->y + sin(eang) * esh;
    double alpha = death_fade_of(FLOOK_BOT) * death_killer_fade_of(FLOOK_BOT);
    death_collapse_pose(FLOOK_BOT, &ex, &ey, &eang);
    if (enemy_santa_back_active && enemy_quick_dash_t > 0)
        eang += (1 - enemy_quick_dash_t / (quick_dash_time * SANTA_BACK_DASH_SCALE)) * 4 * pi;
    double draw_angle = fighter_loutka_draw_angle(FLOOK_BOT, look, eang);
    if (look != LOOK_NONE && alpha >= 1) {
        draw_motion_ghosts(ex, ey, mb_edx, mb_edy, ehw, es, look_tex(look, punching), sprite_a(draw_angle));
    }
    if (((((enemy_dash_active > 0 && enemy_dash_windup_t <= 0) || enemy_quick_dash_t > 0 || enemy->state == 4) &&
          death_active() == 0) || death_enemy_dash_trail_visible() == 1) &&
        look != LOOK_NONE && alpha >= 1) {
        draw_dash_cube_trail(ex, ey, eang, look, punching, enemy_scale);
    }
    if (look == LOOK_NONE) {
        if (alpha > 0) {
            rect(ex - ehw, ey - ehw, 2 * ehw, 2 * ehw, ui_alpha_color(fighter_fallback_rgb, alpha));
            draw_solid_cube_sunlight(ex, ey, ehw);
        }
    } else {
        const char *art = look_tex(look, punching);
        if (alpha >= 1) {
            if (enemy_stretch > 0.0001) {
                tex_stretch(ex - enemy_half_x, ey - enemy_half_y, art, sprite_a(draw_angle),
                            enemy_cross_scale, enemy_forward_scale);
            } else {
                tex(ex - ehw, ey - ehw, art, sprite_a(draw_angle), es);
            }
            /* use the exact same directional-light path and strength as the
             * local and online fighters. */
            draw_fighter_sunlight(ex, ey, ehw, art, sprite_a(draw_angle), es, look);
        } else {
            /* the shared death collapse fades the fallen fighter out. */
            tex_alpha(ex - ehw, ey - ehw, art, sprite_a(draw_angle), es, alpha);
        }
    }
    draw_fighter_tint(ex, ey, draw_angle, look, punching, enemy_scale, death_tint_alpha(enemy_pale_tint(), alpha));
    if (alpha > 0) {
        draw_purple_guard(enemy->x, enemy->y, (enemy_class == CLASS_IZUM && egrab_parry_t > 0) * alpha, enemy_scale);
    }
}

static void draw_battle_hud_bar(double x, double y, double w, double h, double cur, double max, uint32_t color,
                                double from_right) {
    double s = ui_battle_controls_scale();
    double alpha = ui_battle_controls_alpha();
    if (s <= 0.001 || alpha <= 0.001) {
        return;
    }
    hud_bar_alpha(x + w * (1 - s) / 2, y + h * (1 - s) / 2, w * s, h * s, cur, max, color, from_right, alpha);
}

static double battle_pad_r(void) {
    return 60;
}
static void draw_pad(double cx, double cy, double r, uint32_t col, const char *label, double scale) {
    double visible = ui_battle_controls_scale();
    double alpha = ui_battle_controls_alpha();
    double draw_x = ui_battle_control_x(cx);
    if (visible <= 0.001 || alpha <= 0.001) {
        return;
    }
    r = r * visible;
    /* consume the shared press pulse, but keep the action colour stable. all
     * combat pads communicate cooldown with the same numeric label. */
    (void)button_press_k_round(draw_x - r, cy - r, r * 2, r * 2, r);
    circle(draw_x, cy, r, ui_alpha_color(col, alpha));
    ring(draw_x, cy, r, 2, ui_alpha_color(0x000000u, alpha));
    text_in_box(label, draw_x - r, cy - r, r * 2, r * 2, ui_alpha_color(0xFFFFFFu, alpha), scale * visible);
}

static void draw_super_pad(double cx, double cy, uint32_t col, const char *label, double cooldown, double disabled) {
    double visible = ui_battle_controls_scale();
    double alpha = ui_battle_controls_alpha();
    double draw_x = ui_battle_control_x(cx);
    double r = battle_super_pad_r() * visible;
    if (visible <= 0.001 || alpha <= 0.001) {
        return;
    }
    /* keep each ability's color stable while cooling down or unavailable;
     * the label communicates state without recoloring the action button. */
    circle(draw_x, cy, r, ui_alpha_color(col, alpha));
    ring(draw_x, cy, r, 2, ui_alpha_color(0x000000u, alpha));
    if (cooldown > 0) {
        text_in_box(ds_num_to_string(floor(cooldown + 0.999)), draw_x - r, cy - r, r * 2, r * 2,
                    ui_alpha_color(0xFFFFFFu, alpha), 0.95 * visible);
    } else if (disabled == 1) {
        text_in_box("-", draw_x - r, cy - r, r * 2, r * 2, ui_alpha_color(0xFFFFFFu, alpha), 0.95 * visible);
    } else if (label && label[0]) {
        text_in_box(label, draw_x - r, cy - r, r * 2, r * 2, ui_alpha_color(0xFFFFFFu, alpha),
                    fit_text_scale(label, r * 1.62, 0.42) * visible);
    }
}

#define SUPER_PAD_FIRST_COL 0x7E2ECEu
#define SUPER_PAD_SECOND_COL 0x1FA855u

/* mirror the touch controls into android's secure player layer while the
 * app-owned encoder reads the clean game window underneath. the layer uses
 * the same positions, colours, opacity, font, scales, cooldown labels and
 * class availability as this path, so the live presentation stays stable. */
static void recording_show_native_controls(void) {
    float state[45] = {0};
    const char *labels[7] = {"", "", "", "", "", "", ""};
    char packed[360];
    double santa_dodge = boss_is_santa_dodge();
    double visible = ui_battle_controls_scale();
    double punch_on = santa_dodge == 1 ? 0 : 1;
    double super_on = santa_dodge == 0 && class_has_super(player_class) == 1 &&
                      (game_state == ST_SOLO || game_state == ST_ONLINE || game_state == ST_BOSS);
    const char *punch_label = punch_cd > 0 ? ds_num_to_string(floor(punch_cd + 0.999)) : tr_punch();
    const char *left_dash_label = dodge_left_cd > 0 ? ds_num_to_string(ceil(dodge_left_cd)) : "<";
    const char *right_dash_label = dodge_right_cd > 0 ? ds_num_to_string(ceil(dodge_right_cd)) : ">";
    const char *first_label = "";
    const char *second_label = "";
    const char *crash_label = "";
    double first_left = super_cd;
    double second_left = super2_cd;
    double first_disabled = 0;
    double second_disabled = 0;
    double punch_scale = punch_cd > 0 ? 0.92 : 0.55;
    double dash_scale = 0.75;
    double first_scale = 0;
    double second_scale = 0;
    double crash_scale = 0;
    double christmas_scale = christmas_cooldown_left() > 0 ? 0.95 :
        fit_text_scale(tr_snowball(), christmas_pad_r() * 1.65, 0.55);

    if (super_on == 1) {
        first_label = super_label_for(player_class, 1);
        second_label = super_label_for(player_class, 2);
        if (player_class == CLASS_IZUM) {
            second_left = izum_reroll_cd;
        } else if (player_class == CLASS_AZUM) {
            first_left = dash_cd;
            second_left = 0;
            second_disabled = azum_revived >= 1 ? 1 : 0;
        } else if (class_is_astra(player_class) == 1) {
            first_left = astra_cd;
            first_disabled = (astra_parry_t > 0 || astra_strike_unlock_t > 0 || astra_grab_ready_t > 0 ||
                              astra_state != 0) ? 1 : 0;
            second_left = 0;
            second_disabled = astra_grab_ready_t > 0 && astra_state == 0 ? 0 : 1;
        } else if (player_class == CLASS_CODECRACKER) {
            first_left = codecracker_super_t > 0 ? codecracker_super_t : super_cd;
            first_disabled = codecracker_super_t > 0 ? 1 : 0;
            second_left = 0;
            second_disabled = codecracker_super_t > 0 ? 0 : 1;
        }
        if (first_left > 0) first_label = ds_num_to_string(floor(first_left + 0.999));
        else if (first_disabled == 1) first_label = "-";
        if (second_left > 0) second_label = ds_num_to_string(floor(second_left + 0.999));
        else if (second_disabled == 1) second_label = "-";
        first_scale = (first_left > 0 || first_disabled == 1)
                          ? 0.95 : fit_text_scale(first_label, battle_super_pad_r() * visible * 1.62, 0.42);
        second_scale = (second_left > 0 || second_disabled == 1)
                           ? 0.95 : fit_text_scale(second_label, battle_super_pad_r() * visible * 1.62, 0.42);
        if (player_class == CLASS_RUBY) {
            crash_label = super_label_for(player_class, 3);
            crash_scale = fit_text_scale(crash_label, battle_super_pad_r() * visible * 1.62, 0.42);
        }
    }

    state[0] = (float)screen_w;
    state[1] = (float)screen_h;
    state[2] = (float)ui_battle_control_x(joy.x);
    state[3] = (float)joy.y;
    state[4] = (float)(joy.r * visible);
    state[5] = (float)(joy.ox * visible);
    state[6] = (float)(joy.oy * visible);
    if (punch_on == 1) {
        state[7] = (float)ui_battle_control_x(atk_x);
        state[8] = (float)atk_y;
        state[9] = (float)(battle_pad_r() * visible);
        state[10] = (float)0xE94560u;
        labels[0] = punch_label;
    }
    if (santa_dodge == 0) {
        state[11] = (float)ui_battle_control_x(dodge_pad_x(-1));
        state[12] = (float)dodge_pad_y();
        state[13] = (float)(dodge_pad_r() * visible);
        state[14] = (float)dodge_slider_offset;
        labels[1] = left_dash_label;
    }
    if (super_on == 1) {
        battle_sync_super_layout();
        state[15] = (float)ui_battle_control_x(atk2_x);
        state[16] = (float)atk2_y;
        state[17] = (float)(battle_super_pad_r() * visible);
        state[18] = (float)SUPER_PAD_FIRST_COL;
        state[19] = (float)ui_battle_control_x(atk3_x);
        state[20] = (float)atk3_y;
        state[21] = (float)(battle_super_pad_r() * visible);
        state[22] = (float)SUPER_PAD_SECOND_COL;
        labels[2] = first_label;
        labels[3] = second_label;
        if (player_class == CLASS_RUBY) {
            state[40] = (float)ui_battle_control_x(atk4_x);
            state[41] = (float)atk4_y;
            state[42] = (float)(battle_super_pad_r() * visible);
            state[43] = (float)SUPER_PAD_SECOND_COL;
            labels[6] = crash_label;
        }
    }
    if (christmas_snowballs_on() == 1 && (game_state == ST_SOLO || game_state == ST_ONLINE)) {
        state[23] = (float)ui_battle_control_x(christmas_pad_x());
        state[24] = (float)christmas_pad_y();
        state[25] = (float)(christmas_pad_r() * visible);
        state[26] = (float)0x6FA6C7u;
        double christmas_left = christmas_cooldown_left();
        labels[4] = christmas_left > 0 ? ds_num_to_string(floor(christmas_left + 0.999)) : tr_snowball();
    }
    state[27] = (float)ui_battle_controls_alpha();
    state[28] = (float)ds_gfx_winter_font();
    state[29] = (float)(punch_scale * visible);
    state[30] = (float)(dash_scale * visible);
    state[31] = (float)(first_scale * visible);
    state[32] = (float)(second_scale * visible);
    state[33] = (float)(christmas_scale * visible);
    state[34] = (float)visible;
    state[44] = (float)(crash_scale * visible);
    state[35] = (float)ui_battle_control_x(dodge_pad_x(1));
    state[36] = (float)dodge_pad_y();
    state[37] = (float)(dodge_pad_r() * visible);
    state[38] = 0;
    state[39] = (float)(dash_scale * visible);
    labels[5] = right_dash_label;
    if (labels[6][0] != '\0') {
        snprintf(packed, sizeof(packed), "%s\n%s\n%s\n%s\n%s\n%s\n%s", labels[0], labels[1], labels[2], labels[3], labels[4], labels[5], labels[6]);
    } else {
        snprintf(packed, sizeof(packed), "%s\n%s\n%s\n%s\n%s\n%s", labels[0], labels[1], labels[2], labels[3], labels[4], labels[5]);
    }
    ds_recording_controls(state, 45, packed);
    recording_native_controls_visible = 1;
}

static void draw_controls(void) {
    /* touch regions stay live while recording. a secure player-layer copy
     * remains visible on the phone but is excluded from the resulting video. */
    if (recording_clean_view() == 1) {
        recording_show_native_controls();
        /* back is drawn after the hurt flash by each battle screen. */
        return;
    }
    recording_hide_native_controls();
    double visible = ui_battle_controls_scale();
    double alpha = ui_battle_controls_alpha();
    double joy_x = ui_battle_control_x(joy.x);
    if (visible > 0.001 && alpha > 0.001) {
        circle(joy_x, joy.y, joy.r * visible, ui_alpha_color(0x000000u, alpha * 0.20));
        ring(joy_x, joy.y, joy.r * visible, 4 * visible, ui_alpha_color(0x000000u, alpha));
        circle(joy_x + joy.ox * visible, joy.y + joy.oy * visible, 34 * visible, ui_alpha_color(0x000000u, alpha));
    }
    if (boss_is_santa_dodge() == 1) {
        return;
    }
    const char *punch_label = tr_punch();
    double punch_label_scale = 0.55;
    if (punch_cd > 0) {
        punch_label = ds_num_to_string(floor(punch_cd + 0.999));
        punch_label_scale = 0.92;
    }
    /* every class, including astra, keeps the basic attack available. */
    draw_pad(atk_x, atk_y, battle_pad_r(), 0xE94560, punch_label, punch_label_scale);
    if (game_state == ST_SOLO || game_state == ST_ONLINE || game_state == ST_BOSS) {
        const char *left_label = dodge_left_cd > 0 ? ds_num_to_string(ceil(dodge_left_cd)) : "<";
        const char *right_label = dodge_right_cd > 0 ? ds_num_to_string(ceil(dodge_right_cd)) : ">";
        double left = ui_battle_control_x(dodge_pad_x(-1));
        double right = ui_battle_control_x(dodge_pad_x(1));
        double y = dodge_pad_y(), h = 60 * visible;
        double x = left - 34 * visible, w = right - left + 68 * visible;
        uint32_t black = ui_alpha_color(0x000000u, alpha);
        uint32_t background = ui_alpha_color(0x000000u, alpha * 0.20);
        if (visible > 0.001 && alpha > 0.001) {
            roundrect(x, y - h / 2, w, h, h / 2, background);
            roundrect_outline(x, y - h / 2, w, h, h / 2, 3 * visible, black);
            text_in_box(left_label, x, y - h / 2, 56 * visible, h, black, 0.65 * visible);
            text_in_box(right_label, x + w - 56 * visible, y - h / 2, 56 * visible, h, black, 0.65 * visible);
            circle((left + right) / 2 + dodge_slider_offset, y, 20 * visible, black);
        }
    }
    if (class_has_super(player_class) == 1 &&
        (game_state == ST_SOLO || game_state == ST_ONLINE || game_state == ST_BOSS)) {
        battle_sync_super_layout();
        const char *first = super_label_for(player_class, 1);
        const char *second = super_label_for(player_class, 2);
        uint32_t first_col = SUPER_PAD_FIRST_COL;
        uint32_t second_col = SUPER_PAD_SECOND_COL;
        double first_left = super_cd;
        double second_left = super2_cd;
        double first_disabled = 0;
        double second_disabled = 0;

        if (player_class == CLASS_IZUM) {
            first_left = super_cd;
            second_left = izum_reroll_cd;
        } else if (player_class == CLASS_AZUM) {
            first_left = dash_cd;
            second_left = 0;
            second_disabled = azum_revived >= 1 ? 1 : 0;
        } else if (class_is_astra(player_class) == 1) {
            first_left = astra_cd;
            first_disabled = (astra_parry_t > 0 || astra_strike_unlock_t > 0 || astra_grab_ready_t > 0 || astra_state != 0) ? 1 : 0;
            second_left = 0;
            second_disabled = astra_grab_ready_t > 0 && astra_state == 0 ? 0 : 1;
        } else if (player_class == CLASS_CODECRACKER) {
            first_left = codecracker_super_t > 0 ? codecracker_super_t : super_cd;
            first_disabled = codecracker_super_t > 0 ? 1 : 0;
            second_left = 0;
            second_disabled = codecracker_super_t > 0 ? 0 : 1;
        }
        else if (player_class == CLASS_RUBY) {
            /* the first pad is run: show its remaining active time. */
            first_left = ruby_run_t;
            first_disabled = ruby_run_t > 0 ? 1 : 0;
        }
        draw_super_pad(atk2_x, atk2_y, first_col, first, first_left, first_disabled);
        draw_super_pad(atk3_x, atk3_y, second_col, second, second_left, second_disabled);
        if (player_class == CLASS_RUBY) {
            /* ruby's crash is always ready: it is an emergency exit, not a
             * cooldown action, so it shows no countdown. */
            draw_super_pad(atk4_x, atk4_y, SUPER_PAD_SECOND_COL, super_label_for(player_class, 3), 0, 0);
            /* the switch pad runs the same transformation cycle as the stone
             * pad, so it shows the shared transform cooldown; invisibility
             * shows its active duration and is disabled while running. */
            draw_super_pad(atk5_x, atk5_y, SUPER_PAD_FIRST_COL, super_label_for(player_class, 4),
                           super_cd, super_cd > 0 ? 1 : 0);
            draw_super_pad(atk6_x, atk6_y, SUPER_PAD_FIRST_COL, super_label_for(player_class, 5),
                           ruby_invis_t, ruby_invis_t > 0 ? 1 : 0);
        }
    }
    draw_christmas_pad();
}

#define RESULT_CURTAIN 0xCC1A1A2E
#define RESULT_ROSE_CURTAIN 0xCC3A1530
#define RESULT_BLUE_CURTAIN 0xCC102A40

static uint32_t result_curtain_color(void) {
    if (winter_theme_on() == 1) {
        return RESULT_BLUE_CURTAIN;
    }
    return new_theme == 1 ? RESULT_CURTAIN : RESULT_ROSE_CURTAIN;
}

static void draw_result(const char *title) {
    double face = result_face_color();
    rect(0, 0, screen_w, screen_h, result_curtain_color());
    double w = 430;
    double h = 250;
    double x = (screen_w - w) / 2;
    double y = screen_h / 2 - h / 2;
    button_face(x, y, w, h, face);
    double reward = 0;
    if (finished == 1) {
        reward = cup_win;
    } else if (finished == 2) {
        reward = 0 - cup_lose;
    }
    ctext_scaled(title, y + 36, 0xFFFFFF, 1.12);
    if (game_state == ST_ONLINE) {
        if (event_mode == 6 && finished == 1 && admin_cups_allowed() == 1) {
            ctext_scaled(language == 1 ? "Победа: +35 кубков" : "Victory: +35 cups", y + 126, 0xFFFFFF, 0.9);
        } else {
            ctext_scaled(tr_cups_online(), y + 126, 0xFFFFFF, 0.9);
        }
    } else if (admin_cups_allowed() == 0) {
        ctext_scaled(finished == 2 ? tr_cups_admin() : tr_cups_cheated(), y + 126, 0xFFFFFF, 0.9);
    } else if (game_state == ST_BOSS && boss_level == 1 && finished == 2) {
        ctext_scaled(language == 1 ? "Босс: кубки не снимаются" : "Boss: no Cups lost", y + 126, 0xFFFFFF, 0.9);
    } else if (finished == 2) {
        ctext_scaled(tr_cups_lose(reward), y + 126, 0xFFFFFF, 0.9);
    } else {
        ctext_scaled(tr_cups_reward(reward), y + 126, 0xFFFFFF, 0.9);
    }
    ctext_scaled(tr_tap_to_return(), y + 188, 0xFFFFFF, 0.62);
}

static void draw_game(void) {
    resolve_fighter_looks();
    motion_blur_track();
    battle_camera_follow();
    battle_camera_begin();
    draw_arena_background();
    battle_camera_end();
    draw_disco();
    draw_field();
    battle_camera_begin();
    draw_impact_blood();
    draw_dust();
    draw_player_shadow_layer();
    draw_enemy_shadow();
    draw_turret_shadows();
    draw_candies();
    draw_christmas_snowballs();
    draw_ice();
    /* the scripted h4c4k0r props are an interface overlay, not map props. */
    battle_camera_end();
    draw_hacker_world();
    battle_camera_begin();
    draw_player_hitbox_layer();
    draw_enemy_hitbox();
    draw_solo_enemy_path();
    draw_ability_hitboxes();
    draw_gift();
    draw_boom();
    draw_enemy_gift();
    draw_enemy_boom();
    draw_universe();
    draw_station();
    draw_enemy_turrets();
    draw_ball();
    draw_enemy_ball();
    draw_codecracker_fx_local();
    draw_azum_revive_fx();
    tick_fighter_blends();
    draw_codecracker_fx_enemy();
    draw_enemy_body();
    double enemy_death_alpha = death_fade_of(FLOOK_BOT) * death_killer_fade_of(FLOOK_BOT);
    draw_status_aura(enemy->x, enemy->y, enemy->size, freeze_rgb, freeze_rim, freeze_a * enemy_death_alpha);
    draw_status_aura(enemy->x, enemy->y, enemy->size, poison_rgb, poison_rim, poison_a * enemy_death_alpha);
    draw_status_aura(enemy->x, enemy->y, enemy->size, stun_rgb, stun_rim, stun_a * enemy_death_alpha);
    /* the local fighter is drawn last so ruby rides over the enemy sprite
     * while passing through it during the run. */
    draw_player_body_layer();
    draw_status_aura(player->x, player->y, player->size, freeze_rgb, freeze_rim, pfreeze_a * death_killer_fade_of(FLOOK_ME));
    draw_status_aura(player->x, player->y, player->size, poison_rgb, poison_rim, ppoison_a * death_killer_fade_of(FLOOK_ME));
    draw_status_aura(player->x, player->y, player->size, stun_rgb, stun_rim, pstun_a * death_killer_fade_of(FLOOK_ME));
    draw_impact_particles();
    battle_camera_end();
    draw_snow();
    if (winter_theme_on() == 1 && death_active() == 0) {
        const char *greet = tr_new_year_greeting();
        text_scaled(greet, screen_w * 0.5 - text_ink_width(greet) * 0.5 * 0.5, screen_h * 0.14,
                    christmas_gold + RGB(0, 0, 0), 0.5);
    }
        draw_screen_fx();
    double w = screen_w / 4;
    draw_battle_hud_bar(20, 20, w, 28, player->hp, player->max_hp, 0x7ED321, 0);
    draw_battle_hud_bar(screen_w - w - 20, 20, w, 28, enemy->hp, enemy->max_hp, 0xE94560, 0);
    draw_controls();
    if (game_state == ST_ONLINE) {
        char label[96];
        double ms = net_write_latency_ms();
        if (net_status() != NET_PLAYING)
            snprintf(label, sizeof(label), "Firebase: connecting");
        else if (ms < 0)
            snprintf(label, sizeof(label), "Firebase: -- ms / %s", net_receive_stream_live() ? "stream" : "poll");
        else
            snprintf(label, sizeof(label), "Firebase write: %.0f ms / %s", ms, net_receive_stream_live() ? "stream" : "poll");
        text_scaled(label, 20, 54, 0xFFFFFFFFu, 0.42);
    }
    draw_hurt_flash();
    draw_battle_back();
    draw_fps_meter();
    draw_hacker_event();
    if (finished == 1) {
        draw_result(tr_victory());
    } else if (finished == 2) {
        draw_result(tr_defeat());
    }
    draw_battle_intro();
}
