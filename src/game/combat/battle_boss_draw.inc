/* Boss fight drawing: lasers, flying shots, abilities and the boss sprite.
 * The boss uses its idle texture normally and the punch texture while a
 * fresh shot is in the air. Each Grounds boss shows its own sprite pair. */

static void boss_draw_lasers(void) {
    if (finished != 0) {
        return;
    }
    double i = 0;
    while (i < boss_laser_n) {
        double x1 = boss_laser_x1[(int)i];
        double y1 = boss_laser_y1[(int)i];
        double x2 = boss_laser_x2[(int)i];
        double y2 = boss_laser_y2[(int)i];
        /* Wide glow under a bright core line, tinted per boss. */
        line(x1, y1, x2, y2, boss_laser_half_w * 2, (uint32_t)boss_laser_glow);
        line(x1, y1, x2, y2, 5, (uint32_t)boss_laser_core);
        i = i + 1;
    }
}

static void boss_draw_projectiles(void) {
    if (finished != 0) {
        return;
    }
    double i = 0;
    while (i < BOSS_PROJ_N) {
        if (boss_proj_life[(int)i] > 0) {
            double r = 14;
            if (boss_proj_ball[(int)i] == 1) {
                r = boss_ball_radius;
                circle(boss_proj_x[(int)i], boss_proj_y[(int)i], r + 4, 0x55FFD020);
                circle(boss_proj_x[(int)i], boss_proj_y[(int)i], r, 0xFFE0A020);
            } else if (boss_is_santa_dodge() == 1) {
                if (tex_ready(SNOWFLAKE_TEX) == 1) {
                    tex(boss_proj_x[(int)i] - 32, boss_proj_y[(int)i] - 32, SNOWFLAKE_TEX,
                        boss_time * 4 + i * 0.7, 1.0);
                } else {
                    circle(boss_proj_x[(int)i], boss_proj_y[(int)i], BOSS_SANTA_FLAKE_RADIUS, 0x5580D8FFu);
                    circle(boss_proj_x[(int)i], boss_proj_y[(int)i], BOSS_SANTA_FLAKE_RADIUS * 0.85, 0xFFFFFFFFu);
                }
            } else {
                double pr = boss_proj_radius;
                if (pr <= 0) {
                    pr = 10;
                }
                circle(boss_proj_x[(int)i], boss_proj_y[(int)i], pr + 4, (uint32_t)boss_proj_glow);
                circle(boss_proj_x[(int)i], boss_proj_y[(int)i], pr, (uint32_t)boss_proj_core);
            }
        }
        i = i + 1;
    }
}

static void boss_draw_body(void) {
    double half_px = fighter_sprite_half(boss_scale);
    double sc = fighter_sprite_scale(boss_scale);
    double bang = enemy->angle;
    double bx = enemy->x;
    double by = enemy->y;
    double alpha = death_fade_of(FLOOK_BOT) * death_killer_fade_of(FLOOK_BOT);
    if (alpha <= 0) {
        return;
    }
    death_collapse_pose(FLOOK_BOT, &bx, &by, &bang);
    const char *name = boss_idle_tex;
    if (boss_shoot_t > 0 || death_strike_pose(FLOOK_BOT, 0) == 1) {
        name = boss_punch_tex;
    }
    if (finished == 0 && class_is_astra(enemy_class) == 1 && egrab_parry_t > 0 &&
        tex_ready(ASTRA_XASTRA_BLOCK_PUNCH_TEX) == 1) {
        name = ASTRA_XASTRA_BLOCK_PUNCH_TEX;
    }
    if (tex_ready(name) == 1) {
        draw_shadow_blur_tex(bx - shadow_off, by + shadow_off, half_px, sc, name, sprite_a(bang),
                             shadow_alpha * 2.5 * clamp(alpha, 0, 1), half_px * 0.07);
        if (alpha >= 1) {
            tex(bx - half_px, by - half_px, name, sprite_a(bang), sc);
            tex_tint(bx - half_px, by - half_px, name, sprite_a(bang), sc, (uint32_t)(int)enemy_pale_tint());
            draw_cube_sunlight(bx, by, half_px, name, sprite_a(bang), sc);
        } else {
            /* The shared death collapse fades the fallen boss out.  The pale
             * overlay would hide the fade, so it is skipped while the boss
             * falls. */
            tex_alpha(bx - half_px, by - half_px, name, sprite_a(bang), sc, alpha);
        }
    } else {
        rect(bx - half_px - shadow_off, by - half_px + shadow_off, half_px * 2, half_px * 2,
             ui_alpha_color(0x00000000u, (0x30 / 255.0) * alpha));
        rect(bx - half_px, by - half_px, half_px * 2, half_px * 2, ui_alpha_color(fighter_fallback_rgb, alpha));
        draw_solid_cube_sunlight(bx, by, half_px);
    }
    if (finished == 0) {
        /* ebuC shield phase and Astra parry stance are visible during combat. */
        draw_guard(enemy->x, enemy->y, enemy->angle, (boss_shield_t > 0) * alpha, boss_scale);
        draw_purple_guard(enemy->x, enemy->y,
                          (class_is_astra(enemy_class) == 1 && egrab_parry_t > 0) * alpha, boss_scale);
    }
}

static void boss_draw(void) {
    boss_draw_lasers();
    boss_draw_projectiles();
    boss_draw_body();
    /* Ded Moroz snow bomb in flight and its boom ring. */
    draw_enemy_gift();
    draw_enemy_boom();
}
