/* boss fight core logic for the grounds levels (offline, not online).
 * every grounds level is its own boss character (battle_boss_ability.inc):
 * own hp pool, fire pattern, movement style and signature ability, and
 * beating a boss unlocks the next one. the shared boss kit: shots are
 * aimed at the place where the player stood boss_aim_delay seconds ago
 * (each boss has its own delay), shots bounce off walls and every bounce
 * leaves a laser that hurts on crossing and fades (boss_laser_life). past
 * half of its hp a boss enrages (stage 2): faster shots, longer lasers,
 * more damage, and its enraged fire pattern replaces the normal one. */

#define BOSS_HIST_N 300
#define BOSS_PROJ_N 16
#define BOSS_LASER_N 14
#define BOSS_SANTA_SURVIVE_TIME 25.0
#define BOSS_SANTA_FLAKE_RADIUS 28.0
#define BOSS_SANTA_FLAKE_SPEED 520.0

/* fire patterns (boss_fire_mode / boss_fire_mode_enraged). */
#define BOSS_FIRE_SINGLE 0
#define BOSS_FIRE_SPREAD 1
#define BOSS_FIRE_BURST 2
#define BOSS_FIRE_RADIAL 3

/* movement styles (boss_move_mode). */
#define BOSS_MOVE_CHASE 0
#define BOSS_MOVE_KITE 1
#define BOSS_MOVE_ORBIT 2
#define BOSS_MOVE_ZIGZAG 3

static double boss_time;
static double boss_shot_t;
static double boss_shoot_t;
static double boss_stage;
static double boss_saved_enemy_scale;
static double boss_dash_t;
static double boss_dash_hit;
static double boss_overclock_t;
static double boss_shield_t;
/* burst volley leftovers: shots still owed by the current burst. */
static double boss_burst_left;
static double boss_burst_t;
static double boss_santa_shot_n;
static double boss_ebuc_phase;
static double boss_hist_x[BOSS_HIST_N];
static double boss_hist_y[BOSS_HIST_N];
static double boss_hist_t[BOSS_HIST_N];
static double boss_hist_head;
static double boss_proj_x[BOSS_PROJ_N];
static double boss_proj_y[BOSS_PROJ_N];
static double boss_proj_vx[BOSS_PROJ_N];
static double boss_proj_vy[BOSS_PROJ_N];
static double boss_proj_life[BOSS_PROJ_N];
static double boss_proj_hit[BOSS_PROJ_N];
static double boss_proj_bx[BOSS_PROJ_N];
static double boss_proj_by[BOSS_PROJ_N];
static double boss_proj_ball[BOSS_PROJ_N];
static double boss_laser_x1[BOSS_LASER_N];
static double boss_laser_y1[BOSS_LASER_N];
static double boss_laser_x2[BOSS_LASER_N];
static double boss_laser_y2[BOSS_LASER_N];
static double boss_laser_left[BOSS_LASER_N];
static double boss_laser_cd[BOSS_LASER_N];
static double boss_laser_n;

static double boss_is_active(void) { return boss_active; }

static double boss_is_santa_dodge(void) {
    return boss_active == 1 && boss_level == 2 ? 1 : 0;
}

/* the levels are named grounds 1..8, one boss per level. */
static const char *boss_level_name(double n) { return ds_concat("Grounds ", ds_num_to_string(n)); }

/* active fire pattern and volley size: enrage swaps both at half hp. */
static double boss_fire_mode_now(void) {
    if (boss_stage >= 1) {
        return boss_fire_mode_enraged;
    }
    return boss_fire_mode;
}

static double boss_volley_now(void) {
    if (boss_stage >= 1) {
        return boss_volley_n_enraged;
    }
    return boss_volley_n;
}

/* enraged past half hp: faster shots, longer lasers, double damage. */
static double boss_interval(void) {
    if (boss_stage >= 1) {
        return boss_enrage_interval;
    }
    if (boss_overclock_t > 0) {
        return boss_shot_interval * 0.5;
    }
    return boss_shot_interval;
}

static double boss_laser_life_now(void) {
    if (boss_stage >= 1) {
        return boss_enrage_laser_life;
    }
    return boss_laser_life;
}

static double boss_projectile_damage_now(void) {
    if (boss_stage >= 1) {
        return boss_projectile_damage * boss_enrage_damage_mult;
    }
    return boss_projectile_damage;
}

static double boss_laser_damage_now(void) {
    if (boss_stage >= 1) {
        return boss_laser_damage * boss_enrage_damage_mult;
    }
    return boss_laser_damage;
}

static void boss_clear(void) {
    double i = 0;
    while (i < BOSS_PROJ_N) {
        boss_proj_life[(int)i] = 0;
        boss_proj_hit[(int)i] = 0;
        i = i + 1;
    }
    i = 0;
    while (i < BOSS_LASER_N) {
        boss_laser_left[(int)i] = 0;
        boss_laser_cd[(int)i] = 0;
        i = i + 1;
    }
    boss_laser_n = 0;
    boss_shot_t = 0;
    boss_shoot_t = 0;
    boss_stage = 0;
    boss_time = 0;
    boss_hist_head = 0;
    boss_ability_t = 0;
    boss_dash_t = 0;
    boss_dash_hit = 0;
    boss_overclock_t = 0;
    boss_shield_t = 0;
    boss_burst_left = 0;
    boss_burst_t = 0;
    boss_santa_shot_n = 0;
    boss_ebuc_phase = 0;
    egrab_parry_t = 0;
}

static void boss_clear_after_finish(void) {
    double i = 0;
    while (i < BOSS_PROJ_N) {
        boss_proj_life[(int)i] = 0;
        boss_proj_hit[(int)i] = 0;
        i = i + 1;
    }
    i = 0;
    while (i < BOSS_LASER_N) {
        boss_laser_left[(int)i] = 0;
        boss_laser_cd[(int)i] = 0;
        i = i + 1;
    }
    boss_laser_n = 0;
    boss_shoot_t = 0;
    boss_dash_t = 0;
    boss_dash_hit = 0;
    boss_overclock_t = 0;
    boss_shield_t = 0;
    boss_burst_left = 0;
    boss_burst_t = 0;
    egrab_parry_t = 0;
}

/* the boss is bigger than a normal enemy: enemy_scale swaps, then restores. */
static void boss_init(void) {
    boss_clear();
    boss_saved_enemy_scale = enemy_scale;
    enemy_scale = boss_scale;
    boss_active = 1;
    boss_shot_t = 1.0;
    boss_setup_level();
    /* the profile may resize this boss; keep hitbox scale in sync. */
    enemy_scale = boss_scale;
    enemy_level = 0;
    enemy->max_hp = boss_hp_now();
    enemy->hp = boss_hp_now();
    enemy->size = 25 * boss_scale;
    enemy->x = screen_w / 2;
    enemy->y = enemy_half() + 20;
    enemy->angle = pi / 2;
    enemy->state = 0;
    enemy->state_time = 0;
    enemy->cooldown = 0;
    enemy->hit = 0;
    enemy->freeze = 0;
    enemy->freeze_slow = 1;
    enemy->poison = 0;
    enemy->poison_tick = 0;
    enemy->poison_damage = 0;
    enemy->stun = 0;
    enemy->mvx = 0;
    enemy->mvy = 0;
    enemy->svx = 0;
    enemy->svy = 0;
    player->x = screen_w / 2;
    player->y = screen_h - 120;
    if (boss_is_santa_dodge() == 1) {
        enemy->x = enemy_half() + 24;
        enemy->y = screen_h * 0.5;
        enemy->angle = 0;
        player->x = screen_w * 0.78;
        player->y = screen_h * 0.5;
        player->angle = pi;
        boss_shot_t = 0.7;
    }
    player_vel_reset();
    ds_log("%s (%s) started, boss hp %g", boss_level_name(boss_level), boss_name_of(boss_level), boss_hp_now());
}

static void boss_cleanup(void) {
    /* beating the boss unlocks the next grounds level. */
    if (finished == 1 && boss_level > ground_won) {
        ground_won = boss_level;
        ds_log("Grounds %g beaten, unlocked up to %g", boss_level, ground_won);
    }
    boss_active = 0;
    boss_clear();
    enemy_scale = boss_saved_enemy_scale;
}

static void boss_record_player(void) {
    double h = boss_hist_head;
    boss_hist_x[(int)h] = player->x;
    boss_hist_y[(int)h] = player->y;
    boss_hist_t[(int)h] = boss_time;
    boss_hist_head = h + 1;
    if (boss_hist_head >= BOSS_HIST_N) {
        boss_hist_head = 0;
    }
}

/* the point where the player was boss_aim_delay seconds ago. */
static void boss_aim_point(double *ax, double *ay) {
    double want = boss_time - boss_aim_delay;
    double best_t = -1;
    double bx = player->x;
    double by = player->y;
    double i = 0;
    while (i < BOSS_HIST_N) {
        double t = boss_hist_t[(int)i];
        if (t <= want && t >= best_t) {
            best_t = t;
            bx = boss_hist_x[(int)i];
            by = boss_hist_y[(int)i];
        }
        i = i + 1;
    }
    *ax = bx;
    *ay = by;
}

static void boss_spawn_laser(double x1, double y1, double x2, double y2) {
    if (dist(x1, y1, x2, y2) < 12) {
        return;
    }
    /* at most boss_max_lasers lasers live at once: the oldest one drops. */
    if (boss_laser_n >= boss_max_lasers) {
        double i = 0;
        while (i < BOSS_LASER_N - 1) {
            boss_laser_x1[(int)i] = boss_laser_x1[(int)i + 1];
            boss_laser_y1[(int)i] = boss_laser_y1[(int)i + 1];
            boss_laser_x2[(int)i] = boss_laser_x2[(int)i + 1];
            boss_laser_y2[(int)i] = boss_laser_y2[(int)i + 1];
            boss_laser_left[(int)i] = boss_laser_left[(int)i + 1];
            boss_laser_cd[(int)i] = boss_laser_cd[(int)i + 1];
            i = i + 1;
        }
        boss_laser_n = boss_max_lasers - 1;
    }
    double n = boss_laser_n;
    boss_laser_x1[(int)n] = x1;
    boss_laser_y1[(int)n] = y1;
    boss_laser_x2[(int)n] = x2;
    boss_laser_y2[(int)n] = y2;
    boss_laser_left[(int)n] = boss_laser_life_now();
    boss_laser_cd[(int)n] = 0;
    boss_laser_n = n + 1;
}

/* spawn one flying shot along a unit direction; pool full means no shot. */
static double boss_spawn_proj(double dx, double dy, double speed) {
    double i = 0;
    while (i < BOSS_PROJ_N) {
        if (boss_proj_life[(int)i] <= 0) {
            boss_proj_x[(int)i] = enemy->x + dx * 40;
            boss_proj_y[(int)i] = enemy->y + dy * 40;
            boss_proj_vx[(int)i] = dx * speed;
            boss_proj_vy[(int)i] = dy * speed;
            boss_proj_life[(int)i] = boss_projectile_life;
            boss_proj_hit[(int)i] = 0;
            boss_proj_ball[(int)i] = 0;
            boss_proj_bx[(int)i] = boss_proj_x[(int)i];
            boss_proj_by[(int)i] = boss_proj_y[(int)i];
            return 1;
        }
        i = i + 1;
    }
    return 0;
}

/* direction toward the spot the player stood boss_aim_delay seconds ago. */
static double boss_aim_angle(void) {
    double ax = player->x;
    double ay = player->y;
    boss_aim_point(&ax, &ay);
    double dx = ax - enemy->x;
    double dy = ay - enemy->y;
    double d = sqrt(dx * dx + dy * dy);
    if (d < 1) {
        dx = player->x - enemy->x;
        dy = player->y - enemy->y;
        d = sqrt(dx * dx + dy * dy);
    }
    if (d < 1) {
        dx = 1;
        dy = 0;
        d = 1;
    }
    return atan2(dy, dx);
}

/* one aimed shot at the given angle (also used for burst follow-ups, which
 * re-aim every round instead of freezing the first angle). */
static void boss_fire_one(double ang, double speed) {
    if (boss_spawn_proj(cos(ang), sin(ang), speed) == 1) {
        boss_shoot_t = 0.25;
        ds_log("boss shot at old player position");
    }
}

/* fire the current pattern. spread/radial volleys leave in the same frame;
 * burst leaves the remaining rounds to boss_tick_burst. */
static void boss_fire(void) {
    double ang = boss_aim_angle();
    double mode = boss_fire_mode_now();
    double n = boss_volley_now();
    double i = 0;
    enemy->angle = ang;
    if (mode == BOSS_FIRE_RADIAL) {
        /* rotating start angle: every volley crosses the arena differently. */
        double start = boss_time * 0.9;
        double speed = boss_projectile_speed * boss_radial_speed_mult;
        double spawned = 0;
        while (i < n) {
            double a = start + i * 2 * pi / n;
            if (boss_spawn_proj(cos(a), sin(a), speed) == 1) {
                spawned = 1;
            }
            i = i + 1;
        }
        if (spawned == 1) {
            boss_shoot_t = 0.25;
            ds_log("boss radial volley");
        }
        return;
    }
    if (mode == BOSS_FIRE_SPREAD) {
        double spawned = 0;
        while (i < n) {
            double a = ang + (i - (n - 1) / 2) * boss_spread_step;
            if (boss_spawn_proj(cos(a), sin(a), boss_projectile_speed) == 1) {
                spawned = 1;
            }
            i = i + 1;
        }
        if (spawned == 1) {
            boss_shoot_t = 0.25;
            ds_log("boss spread volley");
        }
        return;
    }
    if (mode == BOSS_FIRE_BURST) {
        boss_fire_one(ang, boss_projectile_speed);
        boss_burst_left = n - 1;
        boss_burst_t = boss_burst_gap;
        return;
    }
    boss_fire_one(ang, boss_projectile_speed);
}

/* burst follow-up rounds, each re-aimed at a fresh old position. */
static void boss_tick_burst(void) {
    if (boss_burst_left <= 0) {
        return;
    }
    boss_burst_t = boss_burst_t - dt;
    if (boss_burst_t > 0) {
        return;
    }
    boss_burst_left = boss_burst_left - 1;
    boss_burst_t = boss_burst_gap;
    boss_fire_one(boss_aim_angle(), boss_projectile_speed);
}

/* ability and hazard ticks live in battle_boss_ability.inc. */

static void boss_santa_fire(void) {
    double r = BOSS_SANTA_FLAKE_RADIUS;
    double sx = enemy->x + enemy_half() * 0.55;
    double sy = enemy->y;
    double ty;
    if (((int)boss_santa_shot_n) % 2 == 0) {
        ty = clamp(player->y + sin(boss_time * 3.7) * 55, r + 32, fmax(r + 32, screen_h - r - 32));
    } else {
        double u = 0.5 + 0.5 * sin(boss_time * 2.1 + boss_santa_shot_n * 1.3);
        ty = (r + 32) + u * fmax(0, screen_h - 2 * (r + 32));
    }
    double tx = screen_w > sx + 80 ? screen_w : sx + 320;
    double dx = tx - sx;
    double dy = ty - sy;
    double d = sqrt(dx * dx + dy * dy);
    if (d < 0.001) {
        dx = 1;
        dy = 0;
        d = 1;
    }
    double ux = dx / d;
    double uy = dy / d;
    double i = 0;
    while (i < BOSS_PROJ_N) {
        if (boss_proj_life[(int)i] <= 0) {
            boss_proj_x[(int)i] = sx;
            boss_proj_y[(int)i] = sy;
            boss_proj_vx[(int)i] = ux * boss_projectile_speed;
            boss_proj_vy[(int)i] = uy * boss_projectile_speed;
            boss_proj_life[(int)i] = 4.0;
            boss_proj_hit[(int)i] = 0;
            boss_proj_ball[(int)i] = 0;
            boss_proj_bx[(int)i] = sx;
            boss_proj_by[(int)i] = sy;
            boss_shoot_t = 0.22;
            boss_santa_shot_n = boss_santa_shot_n + 1;
            ability_snd(SNOWFLAKE_SOUND);
            return;
        }
        i = i + 1;
    }
}

static void boss_tick_projectiles(void) {
    double santa_dodge = boss_is_santa_dodge();
    double i = 0;
    while (i < BOSS_PROJ_N) {
        if (boss_proj_life[(int)i] > 0) {
            boss_proj_life[(int)i] = boss_proj_life[(int)i] - dt;
            if (boss_proj_life[(int)i] <= 0) {
                boss_proj_life[(int)i] = 0;
            } else if (santa_dodge == 1) {
                double r = BOSS_SANTA_FLAKE_RADIUS;
                boss_proj_x[(int)i] = boss_proj_x[(int)i] + boss_proj_vx[(int)i] * dt;
                boss_proj_y[(int)i] = boss_proj_y[(int)i] + boss_proj_vy[(int)i] * dt;
                if (boss_proj_x[(int)i] > screen_w + r + 32 ||
                    boss_proj_y[(int)i] < -r - 32 ||
                    boss_proj_y[(int)i] > screen_h + r + 32) {
                    boss_proj_life[(int)i] = 0;
                } else if (boss_proj_hit[(int)i] == 0 &&
                           dist(boss_proj_x[(int)i], boss_proj_y[(int)i], player->x, player->y) < player_half() + r) {
                    boss_proj_hit[(int)i] = 1;
                    boss_proj_life[(int)i] = 0;
                    if (revive_prot <= 0) {
                        if (take_damage_at(boss_projectile_damage, boss_proj_x[(int)i], boss_proj_y[(int)i]) == 1) {
                            return;
                        }
                    }
                }
            } else {
                double r = boss_proj_radius;
                double bounced = 0;
                if (r <= 0) {
                    r = 10;
                }
                if (boss_proj_ball[(int)i] == 1) {
                    r = boss_ball_radius;
                }
                boss_proj_x[(int)i] = boss_proj_x[(int)i] + boss_proj_vx[(int)i] * dt;
                boss_proj_y[(int)i] = boss_proj_y[(int)i] + boss_proj_vy[(int)i] * dt;
                if (boss_proj_x[(int)i] < r) {
                    boss_proj_x[(int)i] = r;
                    boss_proj_vx[(int)i] = 0 - boss_proj_vx[(int)i];
                    bounced = 1;
                }
                if (boss_proj_x[(int)i] > screen_w - r) {
                    boss_proj_x[(int)i] = screen_w - r;
                    boss_proj_vx[(int)i] = 0 - boss_proj_vx[(int)i];
                    bounced = 1;
                }
                if (boss_proj_y[(int)i] < r) {
                    boss_proj_y[(int)i] = r;
                    boss_proj_vy[(int)i] = 0 - boss_proj_vy[(int)i];
                    bounced = 1;
                }
                if (boss_proj_y[(int)i] > screen_h - r) {
                    boss_proj_y[(int)i] = screen_h - r;
                    boss_proj_vy[(int)i] = 0 - boss_proj_vy[(int)i];
                    bounced = 1;
                }
                /* every bounce leaves a laser behind the flying shot. */
                if (bounced == 1) {
                    boss_spawn_laser(boss_proj_bx[(int)i], boss_proj_by[(int)i], boss_proj_x[(int)i],
                                     boss_proj_y[(int)i]);
                    boss_proj_bx[(int)i] = boss_proj_x[(int)i];
                    boss_proj_by[(int)i] = boss_proj_y[(int)i];
                }
                if (boss_proj_hit[(int)i] == 0 &&
                    dist(boss_proj_x[(int)i], boss_proj_y[(int)i], player->x, player->y) < player_half() + r) {
                    boss_proj_hit[(int)i] = 1;
                    if (revive_prot <= 0) {
                        double dmg = boss_projectile_damage_now();
                        if (boss_proj_ball[(int)i] == 1) {
                            dmg = boss_ball_damage_now();
                        }
                        if (take_damage_at(dmg, boss_proj_x[(int)i], boss_proj_y[(int)i]) == 1) {
                            return;
                        }
                    }
                }
            }
        }
        i = i + 1;
    }
}

static void boss_tick_lasers(void) {
    double i = 0;
    while (i < boss_laser_n) {
        boss_laser_left[(int)i] = boss_laser_left[(int)i] - dt;
        if (boss_laser_cd[(int)i] > 0) {
            boss_laser_cd[(int)i] = boss_laser_cd[(int)i] - dt;
            if (boss_laser_cd[(int)i] < 0) {
                boss_laser_cd[(int)i] = 0;
            }
        }
        if (boss_laser_left[(int)i] <= 0) {
            double k = i;
            while (k < boss_laser_n - 1) {
                boss_laser_x1[(int)k] = boss_laser_x1[(int)k + 1];
                boss_laser_y1[(int)k] = boss_laser_y1[(int)k + 1];
                boss_laser_x2[(int)k] = boss_laser_x2[(int)k + 1];
                boss_laser_y2[(int)k] = boss_laser_y2[(int)k + 1];
                boss_laser_left[(int)k] = boss_laser_left[(int)k + 1];
                boss_laser_cd[(int)k] = boss_laser_cd[(int)k + 1];
                k = k + 1;
            }
            boss_laser_n = boss_laser_n - 1;
        } else {
            /* touching a laser costs hp, then it needs a short rest. */
            if (boss_laser_cd[(int)i] <= 0 && revive_prot <= 0) {
                double d = boss_seg_dist(player->x, player->y, boss_laser_x1[(int)i], boss_laser_y1[(int)i],
                                         boss_laser_x2[(int)i], boss_laser_y2[(int)i]);
                if (d < player_half() + boss_laser_half_w) {
                    boss_laser_cd[(int)i] = 0.8;
                    double mx = (boss_laser_x1[(int)i] + boss_laser_x2[(int)i]) / 2;
                    double my = (boss_laser_y1[(int)i] + boss_laser_y2[(int)i]) / 2;
                    if (take_damage_at(boss_laser_damage_now(), mx, my) == 1) {
                        return;
                    }
                }
            }
            i = i + 1;
        }
    }
}

static void boss_tick(void) {
    if (finished != 0) {
        return;
    }
    boss_time = boss_time + dt;
    boss_record_player();
    if (boss_shoot_t > 0) {
        boss_shoot_t = boss_shoot_t - dt;
        if (boss_shoot_t < 0) {
            boss_shoot_t = 0;
        }
    }
    if (boss_is_santa_dodge() == 1) {
        enemy->x = enemy_half() + 24;
        enemy->y = screen_h * 0.5;
        enemy->angle = 0;
        double left = BOSS_SANTA_SURVIVE_TIME - boss_time;
        enemy->max_hp = BOSS_SANTA_SURVIVE_TIME;
        enemy->hp = left > 0 ? left : 0;
        if (left <= BOSS_SANTA_SURVIVE_TIME * 0.5 && boss_stage < 1) {
            boss_stage = 1;
            ds_log("Grounds 2 Santa phase 2 started");
        }
        if (left <= 0) {
            finish_game(1);
            return;
        }
        boss_shot_t = boss_shot_t - dt;
        if (boss_shot_t <= 0) {
            boss_santa_fire();
            boss_shot_t = boss_interval();
        }
        boss_tick_projectiles();
        return;
    }
    /* the one boss has two stages: past half of its hp it enrages. */
    double frac = 1;
    if (enemy->max_hp > 0) {
        frac = enemy->hp / enemy->max_hp;
    }
    double stage = 0;
    if (frac <= 0.5) {
        stage = 1;
    }
    if (stage > boss_stage) {
        boss_stage = stage;
        ds_gfx_shake(4, 0.15);
        ds_log("Grounds %g boss enraged, stage %g", boss_level, boss_stage);
    }
    boss_tick_poison();
    if (finished != 0) {
        return;
    }
    if (enemy->freeze > 0) {
        enemy->freeze = enemy->freeze - dt;
        if (enemy->freeze < 0) {
            enemy->freeze = 0;
        }
    }
    if (enemy->stun > 0) {
        enemy->stun = enemy->stun - dt;
        if (enemy->stun < 0) {
            enemy->stun = 0;
        }
    }
    /* movement style per boss: chase, keep-distance kite, orbit strafing or
     * a zigzag rush. the boss always faces the player. */
    double dx = player->x - enemy->x;
    double dy = player->y - enemy->y;
    double d = sqrt(dx * dx + dy * dy);
    if (d > 0.001) {
        enemy->angle = atan2(dy, dx);
    }
    double ux = 1;
    double uy = 0;
    if (d > 0.001) {
        ux = dx / d;
        uy = dy / d;
    }
    /* perpendicular unit vector (-uy, ux). */
    double mvx = ux;
    double mvy = uy;
    if (boss_move_mode == BOSS_MOVE_KITE) {
        double t = clamp((d - boss_pref_dist) / 140, -1, 1);
        double strafe = sin(boss_time * 0.9) * 0.7;
        mvx = ux * t - uy * strafe;
        mvy = uy * t + ux * strafe;
    } else if (boss_move_mode == BOSS_MOVE_ORBIT) {
        double t = clamp((d - boss_pref_dist) / 180, -1, 1) * 0.7;
        double dir = sin(boss_time * 0.5235987756) >= 0 ? 1 : -1;
        mvx = ux * t - uy * dir;
        mvy = uy * t + ux * dir;
    } else if (boss_move_mode == BOSS_MOVE_ZIGZAG) {
        double sway = sin(boss_time * 3.1) * 0.75;
        mvx = ux - uy * sway;
        mvy = uy + ux * sway;
    }
    double ml = sqrt(mvx * mvx + mvy * mvy);
    if (ml > 0.001) {
        mvx = mvx / ml;
        mvy = mvy / ml;
    } else {
        mvx = 0;
        mvy = 0;
    }
    double spd = boss_speed * CUBE_SPEED_MULT;
    if (boss_dash_t > 0) {
        spd = spd * boss_dash_speed_mult;
    }
    if (boss_overclock_t > 0) {
        spd = spd * 1.9;
    }
    if (enemy->freeze > 0) {
        spd = spd * enemy->freeze_slow;
    }
    if (enemy->stun > 0 || punch_enemy_push_left > 0) {
        spd = 0;
    }
    if (spd > 0 && ml > 0.001) {
        enemy->x = enemy->x + mvx * spd * dt;
        enemy->y = enemy->y + mvy * spd * dt;
        if (enemy->x < enemy_half()) {
            enemy->x = enemy_half();
        }
        if (enemy->x > screen_w - enemy_half()) {
            enemy->x = screen_w - enemy_half();
        }
        if (enemy->y < enemy_half()) {
            enemy->y = enemy_half();
        }
        if (enemy->y > screen_h - enemy_half()) {
            enemy->y = screen_h - enemy_half();
        }
    }
    boss_shot_t = boss_shot_t - dt;
    if (boss_shot_t <= 0) {
        boss_fire();
        boss_shot_t = boss_interval();
    }
    boss_tick_projectiles();
    if (finished != 0) {
        return;
    }
    boss_tick_burst();
    boss_tick_ability();
    tick_enemy_gift();
    if (finished != 0) {
        return;
    }
    boss_tick_lasers();
}
