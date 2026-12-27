/* Grounds boss roster: every level is a different fighter with its own
 * stat profile, fire pattern, movement style and signature ability (see
 * boss_setup_level). Fire/move modes themselves are defined in
 * battle_boss.inc. Beating a boss unlocks the next level (boss_cleanup). */

#define BOSS_ABILITY_NONE 0
#define BOSS_ABILITY_SNOW 1
#define BOSS_ABILITY_BALL 2
#define BOSS_ABILITY_DASH 3
#define BOSS_ABILITY_PARRY 4
#define BOSS_ABILITY_OVERCLOCK 5
#define BOSS_ABILITY_HEAL 6
#define BOSS_ABILITY_BLINK 7

static double boss_seg_dist(double px, double py, double x1, double y1, double x2, double y2) {
    double dx = x2 - x1;
    double dy = y2 - y1;
    double len2 = dx * dx + dy * dy;
    if (len2 < 0.0001) {
        return dist(px, py, x1, y1);
    }
    double t = ((px - x1) * dx + (py - y1) * dy) / len2;
    if (t < 0) {
        t = 0;
    }
    if (t > 1) {
        t = 1;
    }
    return dist(px, py, x1 + dx * t, y1 + dy * t);
}

static void boss_tick_poison(void) {
    if (enemy->poison <= 0) {
        return;
    }
    if (enemy->poison_tick <= 0) {
        enemy->poison_tick = santa_poison_tick_interval;
    }
    enemy->poison = tick_down(enemy->poison);
    enemy->poison_tick = enemy->poison_tick - dt;
    if (enemy->poison_tick <= 0) {
        double tick_dmg = player_damage_bonus(player_santa_poison_damage_for(player_level));
        if (player_level >= 3 && enemy->poison_damage > 0) {
            tick_dmg = enemy->poison_damage;
        }
        enemy->poison = 0;
        enemy->poison_tick = 0;
        enemy->poison_damage = 0;
        if (enemy_apply_damage(tick_dmg) == 1) {
            return;
        }
    } else if (enemy->poison <= 0) {
        enemy->poison = 0;
        enemy->poison_tick = 0;
        enemy->poison_damage = 0;
    }
}

static double boss_ability_kind_of(double level) { return level - 1; }

/* Each boss carries its own HP pool (boss_hp is set per level below), so the
 * gauntlet is not a flat +15 ladder: tanks spike, snipers stay fragile. */
static double boss_hp_now(void) { return boss_hp; }

static double boss_ball_damage_now(void) {
    if (boss_stage >= 1) {
        return boss_ball_damage * boss_enrage_damage_mult;
    }
    return boss_ball_damage;
}

/* Display names follow the UI language like the class names do. */
static const char *boss_name_of(double level) {
    double ru = language == 1;
    if (level == 2) {
        return ru ? "Дед Мороз" : "Santa";
    }
    if (level == 3) {
        return ru ? "ЭбуК" : "EbuC";
    }
    if (level == 4) {
        return ru ? "Азум" : "Azum";
    }
    if (level == 5) {
        return ru ? "Астра" : "Astra";
    }
    if (level == 6) {
        return ru ? "Золотой" : "Golden";
    }
    if (level == 7) {
        return ru ? "Зомби-Азум" : "Zombie Azum";
    }
    if (level == 8) {
        return ru ? "Пустота" : "Void";
    }
    if (level == 1) {
        return ru ? "Громила" : "Brute";
    }
    return ru ? "Босс" : "Boss";
}

/* Signature color per boss: level nodes, the enemy HP bar and the boss name
 * all use it, so each fighter is recognizable before its first shot. */
static uint32_t boss_level_color(double level) {
    if (level == 2) {
        return 0x40C8FF;
    }
    if (level == 3) {
        return 0xFFB020;
    }
    if (level == 4) {
        return 0x9B40FF;
    }
    if (level == 5) {
        return 0xE0B0FF;
    }
    if (level == 6) {
        return 0xFFC81E;
    }
    if (level == 7) {
        return 0x3DD33D;
    }
    if (level == 8) {
        return 0xB040FF;
    }
    return 0xE64560;
}

/* Full per-level profile. Every field is written for every level (starting
 * from the Grounds 1 defaults) so nothing leaks from the previous boss. */
static void boss_setup_level(void) {
    enemy_class = CLASS_ORDINARY;
    boss_idle_tex = BOSS_TEX;
    boss_punch_tex = BOSS_PUNCH_TEX;
    boss_ability_kind = boss_ability_kind_of(boss_level);
    boss_display_name = boss_name_of(boss_level);
    /* Grounds 1 "Brute": the tutorial boss. Plain aimed shots and a simple
     * chase; stays single-shot even when enraged. */
    boss_hp = 100;
    boss_speed = 55;
    boss_scale = 2.3;
    boss_shot_interval = 2.2;
    boss_enrage_interval = 1.6;
    boss_aim_delay = 2.0;
    boss_projectile_speed = 300;
    boss_projectile_damage = 1;
    boss_laser_damage = 2;
    boss_laser_life = 3.0;
    boss_enrage_laser_life = 3.8;
    boss_enrage_damage_mult = 2.0;
    boss_laser_half_w = 9;
    boss_max_lasers = 8;
    boss_ability_cd = 0;
    boss_fire_mode = BOSS_FIRE_SINGLE;
    boss_fire_mode_enraged = BOSS_FIRE_SPREAD;
    boss_move_mode = BOSS_MOVE_CHASE;
    boss_pref_dist = 0;
    boss_volley_n = 1;
    boss_volley_n_enraged = 3;
    boss_spread_step = 0.18;
    boss_burst_gap = 0.16;
    boss_radial_speed_mult = 0.55;
    boss_proj_radius = 10;
    boss_heal_frac = 0;
    boss_blink_dist = 0;
    boss_dash_time = 0.7;
    boss_dash_speed_mult = 3.2;
    boss_dash_damage = 2;
    boss_overclock_time = 3.0;
    boss_shield_time = 3.0;
    boss_ball_speed = 170;
    boss_ball_life = 6.0;
    boss_ball_damage = 3;
    boss_ball_radius = 22;
    boss_laser_glow = 0x55FF4040;
    boss_laser_core = 0xFFFF8080;
    boss_proj_glow = 0x55FF2020;
    boss_proj_core = 0xFFFF6060;
    if (boss_level <= 1) {
        /* Brute is the introductory boss: keep him approachable and single-shot
         * even when enraged instead of fanning three projectiles. */
        boss_hp = 70;
        boss_speed = 42;
        boss_shot_interval = 2.6;
        boss_enrage_interval = 2.2;
        boss_projectile_speed = 250;
        boss_laser_damage = 1;
        boss_laser_life = 2.2;
        boss_enrage_laser_life = 2.6;
        boss_enrage_damage_mult = 1.0;
        boss_fire_mode_enraged = BOSS_FIRE_SINGLE;
        boss_volley_n_enraged = 1;
    } else if (boss_level == 2) {
        /* Ded Moroz / Santa: dodge-only battle. Stands on the left facing
         * right and throws fast full-size snowflakes while the player dodges
         * from the right side using only the joystick. */
        enemy_class = CLASS_SANTA;
        boss_idle_tex = SANTA_TEX;
        boss_punch_tex = SANTA_PUNCH_TEX;
        boss_ability_kind = BOSS_ABILITY_NONE;
        boss_hp = BOSS_SANTA_SURVIVE_TIME;
        boss_speed = 0;
        boss_scale = 2.1;
        boss_shot_interval = 0.55;
        boss_enrage_interval = 0.40;
        boss_aim_delay = 0;
        boss_projectile_speed = BOSS_SANTA_FLAKE_SPEED;
        boss_projectile_damage = 1.5;
        boss_enrage_damage_mult = 1.0;
        boss_laser_life = 0;
        boss_enrage_laser_life = 0;
        boss_max_lasers = 0;
        boss_ability_cd = 0;
        boss_proj_radius = BOSS_SANTA_FLAKE_RADIUS;
        boss_fire_mode = BOSS_FIRE_SINGLE;
        boss_fire_mode_enraged = BOSS_FIRE_SINGLE;
        boss_move_mode = BOSS_MOVE_CHASE;
        boss_pref_dist = 0;
        boss_laser_glow = 0x5540C8FF;
        boss_laser_core = 0xFFBFEFFF;
        boss_proj_glow = 0x5540C8FF;
        boss_proj_core = 0xFFBFEFFF;
    } else if (boss_level == 3) {
        /* EbuC, the tactician: readable rotating volleys instead of instant
         * burst damage, alternating between a bouncing energy ball + short
         * shield and an unshielded 3-way volley punish window. */
        enemy_class = CLASS_EBUC;
        boss_idle_tex = EBUC_TEX;
        boss_punch_tex = EBUC_PUNCH_TEX;
        boss_hp = 125;
        boss_speed = 46;
        boss_scale = 2.7;
        boss_shot_interval = 3.0;
        boss_enrage_interval = 2.3;
        boss_aim_delay = 1.6;
        boss_projectile_speed = 260;
        boss_projectile_damage = 1;
        boss_laser_damage = 1;
        boss_enrage_damage_mult = 1.0;
        boss_laser_life = 2.2;
        boss_enrage_laser_life = 2.8;
        boss_max_lasers = 6;
        boss_ability_cd = 6.5;
        boss_fire_mode = BOSS_FIRE_RADIAL;
        boss_fire_mode_enraged = BOSS_FIRE_RADIAL;
        boss_volley_n = 4;
        boss_volley_n_enraged = 5;
        boss_radial_speed_mult = 0.72;
        boss_shield_time = 1.8;
        boss_ball_damage = 2;
        boss_laser_glow = 0x55FFB020;
        boss_laser_core = 0xFFFFE080;
        boss_proj_glow = 0x55FFB020;
        boss_proj_core = 0xFFFFE080;
    } else if (boss_level == 4) {
        /* Azum, the hunter: fastest chase in the gauntlet, short-lived
         * lasers, and three-round bursts. His dash is the real threat. */
        enemy_class = CLASS_AZUM;
        boss_idle_tex = AZUM_TEX;
        boss_punch_tex = AZUM_PUNCH_TEX;
        boss_hp = 120;
        boss_speed = 98;
        boss_scale = 2.2;
        boss_shot_interval = 2.6;
        boss_enrage_interval = 2.0;
        boss_aim_delay = 1.4;
        boss_projectile_speed = 360;
        boss_laser_life = 2.2;
        boss_enrage_laser_life = 3.2;
        boss_max_lasers = 6;
        boss_ability_cd = 4.2;
        boss_fire_mode = BOSS_FIRE_BURST;
        boss_fire_mode_enraged = BOSS_FIRE_BURST;
        boss_volley_n = 3;
        boss_volley_n_enraged = 4;
        boss_burst_gap = 0.16;
        boss_dash_time = 0.55;
        boss_dash_speed_mult = 4.2;
        boss_laser_glow = 0x559B40FF;
        boss_laser_core = 0xFFD0A0FF;
        boss_proj_glow = 0x559B40FF;
        boss_proj_core = 0xFFD0A0FF;
    } else if (boss_level == 5) {
        /* Astra, the duelist: smallest body, orbits the player at mid range
         * and fans three shots (five enraged). Parry stance unchanged. */
        enemy_class = CLASS_ASTRA;
        boss_idle_tex = ASTRA_TEX;
        boss_punch_tex = ASTRA_PUNCH_TEX;
        boss_hp = 125;
        boss_speed = 82;
        boss_scale = 2.0;
        boss_shot_interval = 2.1;
        boss_enrage_interval = 1.5;
        boss_aim_delay = 1.1;
        boss_projectile_speed = 340;
        boss_max_lasers = 10;
        boss_ability_cd = 5.0;
        boss_fire_mode = BOSS_FIRE_SPREAD;
        boss_fire_mode_enraged = BOSS_FIRE_SPREAD;
        boss_volley_n = 3;
        boss_volley_n_enraged = 5;
        boss_spread_step = 0.17;
        boss_move_mode = BOSS_MOVE_ORBIT;
        boss_pref_dist = 260;
        boss_laser_glow = 0x55E0B0FF;
        boss_laser_core = 0xFFF0DFFF;
        boss_proj_glow = 0x55E0B0FF;
        boss_proj_core = 0xFFF0DFFF;
    } else if (boss_level == 6) {
        /* Golden, the finale of the first six: zigzag chase, fast heavy
         * shots and overclock. Enraged he stops aiming and floods the arena
         * with a radial volley every cycle. */
        boss_idle_tex = ORDINARY_GOLD_TEX;
        boss_punch_tex = ORDINARY_GOLD_PUNCH_TEX;
        boss_hp = 175;
        boss_speed = 78;
        boss_scale = 2.55;
        boss_shot_interval = 1.9;
        boss_enrage_interval = 1.3;
        boss_aim_delay = 1.3;
        boss_projectile_speed = 400;
        boss_projectile_damage = 2;
        boss_laser_damage = 3;
        boss_laser_life = 3.4;
        boss_enrage_laser_life = 4.5;
        boss_max_lasers = 12;
        boss_ability_cd = 6.5;
        boss_fire_mode = BOSS_FIRE_SPREAD;
        boss_fire_mode_enraged = BOSS_FIRE_RADIAL;
        boss_volley_n = 3;
        boss_volley_n_enraged = 8;
        boss_spread_step = 0.22;
        boss_radial_speed_mult = 0.6;
        boss_move_mode = BOSS_MOVE_ZIGZAG;
        boss_proj_radius = 11;
        boss_laser_glow = 0x55FFC81E;
        boss_laser_core = 0xFFFFF0A0;
        boss_proj_glow = 0x55FFC81E;
        boss_proj_core = 0xFFFFF0A0;
    } else if (boss_level == 7) {
        /* Zombie Azum: slow, huge shots, relentless chase. His ability is
         * hunger: every few seconds he eats back a chunk of the damage, so
         * he must be finished off, not chipped. */
        enemy_class = CLASS_AZUM;
        boss_idle_tex = AZUM_ZOMBIE_TEX;
        boss_punch_tex = AZUM_ZOMBIE_PUNCH_TEX;
        boss_hp = 190;
        boss_speed = 50;
        boss_scale = 2.5;
        boss_shot_interval = 2.3;
        boss_enrage_interval = 1.7;
        boss_aim_delay = 2.3;
        boss_projectile_speed = 280;
        boss_projectile_damage = 2;
        boss_laser_damage = 3;
        boss_enrage_laser_life = 4.2;
        boss_max_lasers = 10;
        boss_ability_cd = 6.0;
        boss_fire_mode_enraged = BOSS_FIRE_SPREAD;
        boss_volley_n_enraged = 3;
        boss_proj_radius = 14;
        boss_heal_frac = 0.08;
        boss_laser_glow = 0x553DD33D;
        boss_laser_core = 0xFFB0FFB0;
        boss_proj_glow = 0x553DD33D;
        boss_proj_core = 0xFFB0FFB0;
    } else if (boss_level == 8) {
        /* Void, the last boss: orbits, fires fast bursts aimed at a very
         * fresh position and blinks next to the player on cooldown.
         * Enraged his bursts turn into a ten-way radial storm. */
        boss_idle_tex = "void_idle.png";
        boss_punch_tex = "void_punch.png";
        boss_hp = 210;
        boss_speed = 68;
        boss_scale = 2.4;
        boss_shot_interval = 2.2;
        boss_enrage_interval = 1.5;
        boss_aim_delay = 0.7;
        boss_projectile_speed = 420;
        boss_projectile_damage = 2;
        boss_laser_damage = 3;
        boss_laser_life = 3.6;
        boss_enrage_laser_life = 5.0;
        boss_max_lasers = 14;
        boss_ability_cd = 4.5;
        boss_fire_mode = BOSS_FIRE_BURST;
        boss_fire_mode_enraged = BOSS_FIRE_RADIAL;
        boss_volley_n = 3;
        boss_volley_n_enraged = 10;
        boss_burst_gap = 0.12;
        boss_radial_speed_mult = 0.6;
        boss_move_mode = BOSS_MOVE_ORBIT;
        boss_pref_dist = 280;
        boss_blink_dist = 230;
        boss_laser_glow = 0x55B040FF;
        boss_laser_core = 0xFFE8C8FF;
        boss_proj_glow = 0x55B040FF;
        boss_proj_core = 0xFFE8C8FF;
    }
    boss_ability_t = boss_ability_cd;
    /* Scale may differ per boss: enemy_scale (hitbox) must follow it, the
     * saved value from before boss_init is restored in boss_cleanup. */
    enemy_scale = boss_scale;
}

static void boss_fire_ball(void) {
    double dx = player->x - enemy->x;
    double dy = player->y - enemy->y;
    double d = sqrt(dx * dx + dy * dy);
    if (d < 1) {
        dx = 1;
        dy = 0;
        d = 1;
    }
    double i = 0;
    while (i < BOSS_PROJ_N) {
        if (boss_proj_life[(int)i] <= 0) {
            boss_proj_life[(int)i] = boss_ball_life;
            boss_proj_x[(int)i] = enemy->x;
            boss_proj_y[(int)i] = enemy->y;
            boss_proj_vx[(int)i] = dx / d * boss_ball_speed;
            boss_proj_vy[(int)i] = dy / d * boss_ball_speed;
            boss_proj_hit[(int)i] = 0;
            boss_proj_ball[(int)i] = 1;
            boss_proj_bx[(int)i] = enemy->x;
            boss_proj_by[(int)i] = enemy->y;
            boss_shoot_t = 0.25;
            ds_log("boss rolled a ball");
            return;
        }
        i = i + 1;
    }
}

/* Zombie hunger: eat back a fraction of the pool. Never past full, never
 * resurrects (the boss is alive when its ability ticks). */
static void boss_ability_heal(void) {
    double want = enemy->hp + enemy->max_hp * boss_heal_frac;
    if (want > enemy->max_hp) {
        want = enemy->max_hp;
    }
    if (want > enemy->hp) {
        enemy->hp = want;
        ds_gfx_shake(2, 0.1);
        ds_log("%s healed to %g", boss_name_of(boss_level), enemy->hp);
    }
}

/* Void blink: reappear at a rotating offset from the player, clamped to the
 * arena like every other movement. The angle advances every blink, so the
 * landing side is never the same twice in a row. */
static void boss_ability_blink(void) {
    double half_px = enemy_half();
    double ang = boss_time * 2.399963 + 0.7;
    double tx = player->x + cos(ang) * boss_blink_dist;
    double ty = player->y + sin(ang) * boss_blink_dist;
    if (tx < half_px + 8) {
        tx = half_px + 8;
    }
    if (tx > screen_w - half_px - 8) {
        tx = screen_w - half_px - 8;
    }
    if (ty < half_px + 8) {
        ty = half_px + 8;
    }
    if (ty > screen_h - half_px - 8) {
        ty = screen_h - half_px - 8;
    }
    enemy->x = tx;
    enemy->y = ty;
    ds_gfx_shake(3, 0.12);
    ds_log("%s blinked next to the player", boss_name_of(boss_level));
}

static void boss_ability_trigger(void) {
    if (boss_ability_kind == BOSS_ABILITY_SNOW) {
        enemy_start_snow();
    } else if (boss_ability_kind == BOSS_ABILITY_BALL) {
        if (((int)boss_ebuc_phase) % 2 == 0) {
            boss_fire_ball();
            boss_shield_t = boss_shield_time;
        } else {
            /* Unshielded punish window: fires a readable 3-shot aimed fan. */
            double base = boss_aim_angle();
            double k = -1;
            while (k <= 1) {
                double a = base + k * 0.24;
                boss_spawn_proj(cos(a), sin(a), boss_projectile_speed * 0.92);
                k = k + 1;
            }
            boss_shoot_t = 0.28;
            ds_gfx_shake(2, 0.08);
        }
        boss_ebuc_phase = boss_ebuc_phase + 1;
    } else if (boss_ability_kind == BOSS_ABILITY_DASH) {
        boss_dash_t = boss_dash_time;
        boss_dash_hit = 0;
    } else if (boss_ability_kind == BOSS_ABILITY_PARRY) {
        egrab_parry_t = 1.6;
    } else if (boss_ability_kind == BOSS_ABILITY_OVERCLOCK) {
        boss_overclock_t = boss_overclock_time;
    } else if (boss_ability_kind == BOSS_ABILITY_HEAL) {
        boss_ability_heal();
    } else if (boss_ability_kind == BOSS_ABILITY_BLINK) {
        boss_ability_blink();
    }
}

static void boss_tick_ability(void) {
    if (boss_dash_t > 0) {
        boss_dash_t = boss_dash_t - dt;
        if (boss_dash_t < 0) {
            boss_dash_t = 0;
        }
        if (boss_dash_hit == 0 && revive_prot <= 0 &&
            dist(player->x, player->y, enemy->x, enemy->y) < enemy_half() + player_half() + 10) {
            boss_dash_hit = 1;
            if (take_damage_at(boss_dash_damage, enemy->x, enemy->y) == 1) {
                return;
            }
        }
    }
    if (boss_overclock_t > 0) {
        boss_overclock_t = tick_down(boss_overclock_t);
    }
    if (boss_shield_t > 0) {
        boss_shield_t = tick_down(boss_shield_t);
    }
    if (egrab_parry_t > 0) {
        egrab_parry_t = tick_down(egrab_parry_t);
    }
    /* Grounds 1 has no signature ability: its cd stays 0 and never fires. */
    if (boss_ability_cd <= 0) {
        return;
    }
    boss_ability_t = boss_ability_t - dt;
    if (boss_ability_t <= 0) {
        boss_ability_t = boss_ability_cd;
        boss_ability_trigger();
    }
}
