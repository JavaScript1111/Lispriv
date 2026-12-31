/* new year ice blocks: light blue semi-transparent cubes that appear on their
 * own during the winter theme. they are solid for both fighters, steer the bot
 * around them and bounce ebuc's projectiles and the snowballs. */

#define ICE_MAX 4
#define ICE_LIFE_MIN 7.0
#define ICE_LIFE_MAX 12.0
#define ICE_SPAWN_MIN 3.0
#define ICE_SPAWN_MAX 6.0
#define ICE_MARGIN 120.0     /* keep ice away from the arena border */

typedef struct {
    double on;
    double x, y, r;
    double rx, ry; /* wall half-extents; zero for winter ice */
    double wall;
    double t;      /* age */
    double life;   /* full lifetime */
    double a;      /* current alpha 0..1 */
} IceBlock;

static IceBlock ice_blocks[ICE_MAX];
static double ice_spawn_cd;
static int obstacle_mode; /* 1 winter ice, 2 permanent solo walls */
static double obstacle_rx(const IceBlock *b) { return b->wall == 1 ? b->rx : b->r; }
static double obstacle_ry(const IceBlock *b) { return b->wall == 1 ? b->ry : b->r; }

static double ice_active(void) {
    if (game_state != ST_SOLO && game_state != ST_ONLINE) {
        return 0;
    }
    if (finished != 0) {
        return 0;
    }
    return winter_theme_on();
}

/* ice only exists while the winter theme is on, so any other mode clears it. */
static void ice_reset(void) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        ice_blocks[i].on = 0;
        ice_blocks[i].a = 0;
        ice_blocks[i].wall = 0;
    }
    ice_spawn_cd = 1.0;
    obstacle_mode = 0;
}

double ice_near_fighter(double x, double y, double gap) {
    if (dist(x, y, player->x, player->y) < gap) {
        return 1;
    }
    if (game_state != ST_ONLINE && dist(x, y, enemy->x, enemy->y) < gap) {
        return 1;
    }
    return 0;
}

/* do not build a wall from touching ice cubes: it leaves an escape route on
 * every side and makes the swept slide solver predictable. */
static double ice_near_block(double x, double y, double gap) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        if (ice_blocks[i].on == 1 && dist(x, y, ice_blocks[i].x, ice_blocks[i].y) < gap) {
            return 1;
        }
    }
    return 0;
}

/* return whether a real ice block is in front of the punch target.  this is
 * deliberately separate from ice_near_fighter(), which only keeps randomly
 * spawned blocks away from fighters. */
static double ice_blocks_punch(double px, double py, double pdx, double pdy, double reach, double width,
                               double tx, double ty) {
    double target_at = along(px, py, pdx, pdy, tx, ty);
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        if (b->on == 0 || target_is_forward(px, py, pdx, pdy, b->x, b->y) == 0) {
            continue;
        }
        if (rects_overlap(px + pdx * (punch_forward_offset + reach / 2),
                          py + pdy * (punch_forward_offset + reach / 2), pdx, pdy,
                          reach / 2, width / 2, b->x, b->y, 1, 0,
                          obstacle_rx(b), obstacle_ry(b)) == 1 &&
            along(px, py, pdx, pdy, b->x, b->y) <= target_at) {
            return 1;
        }
    }
    return 0;
}

static int ice_free_slot(void) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        if (ice_blocks[i].on == 0) {
            return i;
        }
    }
    return -1;
}

static void ice_spawn_one(void) {
    int slot = ice_free_slot();
    int tries = 0;
    if (slot < 0) {
        return;
    }
    while (tries < 20) {
        double x = ICE_MARGIN + (rand() % 1000) / 1000.0 * (battle_world_w() - 2 * ICE_MARGIN);
        double y = ICE_MARGIN + (rand() % 1000) / 1000.0 * (battle_world_h() - 2 * ICE_MARGIN);
        tries++;
        if (ice_near_fighter(x, y, 170) == 1 || ice_near_block(x, y, ICE_HALF * 3.2) == 1) {
            continue;
        }
        ice_blocks[slot].on = 1;
        ice_blocks[slot].x = x;
        ice_blocks[slot].y = y;
        ice_blocks[slot].r = ICE_HALF;
        ice_blocks[slot].wall = 0;
        ice_blocks[slot].t = 0;
        ice_blocks[slot].life = ICE_LIFE_MIN + (rand() % 1000) / 1000.0 * (ICE_LIFE_MAX - ICE_LIFE_MIN);
        ice_blocks[slot].a = 0;
        return;
    }
}

/* deterministic obstacle rng so every client in a room builds the same walls
 * from the same seed. xorshift64* gives a cheap, well-spread sequence. */
static unsigned long long room_rng_state;
static double room_rand(void) {
    unsigned long long x = room_rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    room_rng_state = x;
    return (double)(x % 1000000ull) / 1000000.0;
}
static double room_rand_range(double lo, double hi) { return lo + room_rand() * (hi - lo); }

/* normal-theme walls last for the whole solo match. generate only after both
 * fighters have been placed; leave wide passages around all obstacles. */
static void walls_spawn_seeded(double seed) {
    room_rng_state = (unsigned long long)(seed < 0 ? 0 : seed) * 0x9E3779B97F4A7C15ull + 0xDEADBEEFCAFEull;
    if (room_rng_state == 0) room_rng_state = 0x123456789ABCDEFull;
    int slot;
    for (slot = 0; slot < 3; ++slot) {
        int tries;
        for (tries = 0; tries < 80; ++tries) {
            double rx = 25 + (double)(unsigned)(room_rand_range(0, 55.999)), ry = 25 + (double)(unsigned)(room_rand_range(0, 55.999));
            double margin_x = rx + 100, margin_y = ry + 100;
            double ww = battle_world_w(), wh = battle_world_h();
            if (ww <= 2 * margin_x || wh <= 2 * margin_y) continue;
            double x = margin_x + room_rand_range(0, 1) * (ww - 2 * margin_x);
            double y = margin_y + room_rand_range(0, 1) * (wh - 2 * margin_y);
            double bound = sqrt(rx * rx + ry * ry);
            if (ice_near_fighter(x, y, bound + 100) == 1 ||
                ice_near_block(x, y, bound + 200) == 1) continue;
            IceBlock *b = &ice_blocks[slot];
            b->on = b->wall = b->a = 1;
            b->x = x; b->y = y; b->rx = rx; b->ry = ry;
            b->r = fmax(rx, ry); b->t = 0; b->life = 0;
            break;
        }
    }
}

/* spawn, age and fade the blocks. called once per battle frame. */
static void ice_tick(void) {
    int i;
    /* a room battle always spawns the permanent seeded walls once, for every
     * theme (normal, snow and ice alike), so the obstacle layout is fixed at
     * creation and shared by everyone. solo keeps its winter-ice / ordinary-wall
     * split. */
    int wanted;
    if (room_theme_active == 1 && game_state == ST_ONLINE) {
        wanted = 2;
    } else {
        wanted = ice_active() == 1 ? 1 :
            (game_state == ST_SOLO && winter_theme_on() != 1 && finished == 0 ? 2 : 0);
    }
    if (wanted != obstacle_mode) {
        ice_reset();
        obstacle_mode = wanted;
        if (wanted == 2) walls_spawn_seeded(room_theme_active == 1 ? room_seed : (double)rand());
    }
    if (wanted != 1) return;
    ice_spawn_cd = ice_spawn_cd - dt;
    if (ice_spawn_cd <= 0) {
        ice_spawn_one();
        ice_spawn_cd = ICE_SPAWN_MIN + (rand() % 1000) / 1000.0 * (ICE_SPAWN_MAX - ICE_SPAWN_MIN);
    }
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        if (b->on == 0) {
            continue;
        }
        b->t = b->t + dt;
        if (b->t >= b->life) {
            b->on = 0;
            b->a = 0;
            continue;
        }
        /* fade in during the first 0.6 s and out during the last 1.2 s. */
        double a = 1;
        if (b->t < 0.6) {
            a = b->t / 0.6;
        } else if (b->life - b->t < 1.2) {
            a = (b->life - b->t) / 1.2;
        }
        b->a = clamp(a, 0, 1);
    }
}

/* test the same round body used by movement against the obstacle rectangle. */
static double ice_point_overlaps(double x, double y, double half) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        if (b->on == 0) continue;
        double cx = clamp(x, b->x - obstacle_rx(b), b->x + obstacle_rx(b));
        double cy = clamp(y, b->y - obstacle_ry(b), b->y + obstacle_ry(b));
        double dx = x - cx, dy = y - cy;
        if (dx * dx + dy * dy < half * half - 0.000001) return 1;
    }
    return 0;
}

/* recover an embedded body to the nearest available candidate outside all
 * blocks. a single nearest-face push can be clamped back into a wall at the
 * arena edge, or into a second overlapping obstacle. four blocks give at most
 * 11 positions per axis, and this search only runs when already embedded. */
static void ice_push_point(double *px, double *py, double half) {
    double xs[3 + 2 * ICE_MAX], ys[3 + 2 * ICE_MAX];
    double minx = half, maxx = battle_world_w() - half;
    double miny = half, maxy = battle_world_h() - half;
    int nx = 0, ny = 0, i, j;
    double best_x = *px, best_y = *py, best_d = 1e100;
    if (ice_point_overlaps(*px, *py, half) == 0 || maxx < minx || maxy < miny) return;
    xs[nx++] = clamp(*px, minx, maxx);
    xs[nx++] = minx; xs[nx++] = maxx;
    ys[ny++] = clamp(*py, miny, maxy);
    ys[ny++] = miny; ys[ny++] = maxy;
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        if (b->on == 0) continue;
        xs[nx++] = clamp(b->x - obstacle_rx(b) - half - 0.05, minx, maxx);
        xs[nx++] = clamp(b->x + obstacle_rx(b) + half + 0.05, minx, maxx);
        ys[ny++] = clamp(b->y - obstacle_ry(b) - half - 0.05, miny, maxy);
        ys[ny++] = clamp(b->y + obstacle_ry(b) + half + 0.05, miny, maxy);
    }
    for (i = 0; i < nx; i++) {
        for (j = 0; j < ny; j++) {
            double dx = xs[i] - *px, dy = ys[j] - *py;
            double d = dx * dx + dy * dy;
            if (d < best_d && ice_point_overlaps(xs[i], ys[j], half) == 0) {
                best_d = d; best_x = xs[i]; best_y = ys[j];
            }
        }
    }
    if (best_d < 1e99) { *px = best_x; *py = best_y; }
}

/* test a swept round object against one block expanded by its radius. */
static double ice_segment_hit_block(const IceBlock *b, double x0, double y0, double x1, double y1, double rad,
                                    double *at, double *nx, double *ny) {
    double minx = b->x - obstacle_rx(b) - rad;
    double maxx = b->x + obstacle_rx(b) + rad;
    double miny = b->y - obstacle_ry(b) - rad;
    double maxy = b->y + obstacle_ry(b) + rad;
    double dx = x1 - x0;
    double dy = y1 - y0;
    double enter = 0;
    double leave = 1;
    double normal_x = 0;
    double normal_y = 0;
    double t1, t2, n1;

    if (fabs(dx) < 0.000001) {
        if (x0 <= minx || x0 >= maxx) {
            return 0;
        }
    } else {
        t1 = (minx - x0) / dx;
        t2 = (maxx - x0) / dx;
        n1 = -1;
        if (t1 > t2) {
            double tmp = t1;
            t1 = t2;
            t2 = tmp;
            n1 = 1;
        }
        if (t1 > enter) {
            enter = t1;
            normal_x = n1;
            normal_y = 0;
        }
        if (t2 < leave) {
            leave = t2;
        }
        if (enter > leave) {
            return 0;
        }
    }
    if (fabs(dy) < 0.000001) {
        if (y0 <= miny || y0 >= maxy) {
            return 0;
        }
    } else {
        t1 = (miny - y0) / dy;
        t2 = (maxy - y0) / dy;
        n1 = -1;
        if (t1 > t2) {
            double tmp = t1;
            t1 = t2;
            t2 = tmp;
            n1 = 1;
        }
        if (t1 > enter) {
            enter = t1;
            normal_x = 0;
            normal_y = n1;
        }
        if (t2 < leave) {
            leave = t2;
        }
        if (enter > leave) {
            return 0;
        }
    }
    if (leave < 0 || enter > 1) {
        return 0;
    }
    *at = clamp(enter, 0, 1);
    *nx = normal_x;
    *ny = normal_y;
    return 1;
}

/* return whether a segment reaches ice. snow effects use this to stop rather
 * than skipping through a block on a long frame. */
static double ice_segment_hits(double x0, double y0, double x1, double y1, double rad) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        double at, nx, ny;
        if (ice_blocks[i].on == 1 && ice_segment_hit_block(&ice_blocks[i], x0, y0, x1, y1, rad, &at, &nx, &ny) == 1) {
            return 1;
        }
    }
    return 0;
}

/* move a fighter without tunnelling through ice. on impact the leftover part
 * of the step is projected along the touched face, so walking diagonally
 * slides around a cube instead of pinning the player in its corner. */
static double ice_move_body(double *px, double *py, double half, double nx, double ny) {
    double x = *px;
    double y = *py;
    double tx = nx;
    double ty = ny;
    double touched = 0;
    int pass;

    ice_push_point(&x, &y, half);
    /* preserve the intended movement relative to the recovered position. */
    tx += x - *px;
    ty += y - *py;
    for (pass = 0; pass < 3; pass++) {
        double hit_at = 2;
        double hit_nx = 0;
        double hit_ny = 0;
        int i;
        for (i = 0; i < ICE_MAX; i++) {
            double at, normal_x, normal_y;
            if (ice_blocks[i].on == 1 &&
                ice_segment_hit_block(&ice_blocks[i], x, y, tx, ty, half, &at, &normal_x, &normal_y) == 1 &&
                at < hit_at) {
                hit_at = at;
                hit_nx = normal_x;
                hit_ny = normal_y;
            }
        }
        if (hit_at > 1) {
            x = tx;
            y = ty;
            break;
        }
        {
            double dx = tx - x;
            double dy = ty - y;
            double remain_x;
            double remain_y;
            double into;
            x = x + dx * hit_at + hit_nx * 0.05;
            y = y + dy * hit_at + hit_ny * 0.05;
            remain_x = dx * (1 - hit_at);
            remain_y = dy * (1 - hit_at);
            into = remain_x * hit_nx + remain_y * hit_ny;
            if (into < 0) {
                remain_x = remain_x - hit_nx * into;
                remain_y = remain_y - hit_ny * into;
            }
            tx = x + remain_x;
            ty = y + remain_y;
            touched = 1;
        }
        ice_push_point(&x, &y, half);
    }
    *px = clamp(x, half, battle_world_w() - half);
    *py = clamp(y, half, battle_world_h() - half);
    ice_push_point(px, py, half);
    return touched;
}

/* ice is solid for the enemy too: the bot walks around a cube instead of
 * passing through it, and the swept solver slides it along the touched face
 * so a diagonal approach keeps going around the block. */
static void ice_move_enemy_body(double *px, double *py, double half, double nx, double ny) {
    ice_move_body(px, py, half, nx, ny);
}

/* steer the bot around an ice cube instead of pushing into it. the cube
 * bends the wanted route along its face towards the shorter way round, so
 * the enemy walks around the block rather than grinding against it. */
static void ice_avoid_vector(double x, double y, double gx, double gy, double *vx, double *vy) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        double dx, dy, d, reach, k, ux, uy, into, px, py, side, push;
        if (b->on == 0) {
            continue;
        }
        dx = x - b->x;
        dy = y - b->y;
        d = sqrt(dx * dx + dy * dy);
        reach = b->r + 110.0;
        if (d > reach || d < 0.001) {
            continue;
        }
        ux = dx / d;
        uy = dy / d;
        /* how much of the wanted route runs into the cube. */
        into = -((*vx) * ux + (*vy) * uy);
        if (into <= 0) {
            continue; /* the route already misses the cube */
        }
        k = (reach - d) / reach;
        /* follow the face of the cube towards the goal. */
        px = -uy;
        py = ux;
        side = px * (gx - x) + py * (gy - y);
        if (side < 0) {
            px = -px;
            py = -py;
        }
        push = k * 200.0 * (into > 260.0 ? 1.0 : into / 260.0);
        *vx = *vx + px * push;
        *vy = *vy + py * push;
    }
}

/* bounce a swept projectile off the first block it reaches. */
static double ice_bounce_ball(double ox, double oy, double *x, double *y, double rad, double *vx, double *vy) {
    double hit_at = 2;
    double hit_nx = 0, hit_ny = 0;
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        double at, nx, ny;
        if (ice_blocks[i].on == 1 &&
            ice_segment_hit_block(&ice_blocks[i], ox, oy, *x, *y, rad, &at, &nx, &ny) == 1 && at < hit_at) {
            hit_at = at;
            hit_nx = nx;
            hit_ny = ny;
        }
    }
    if (hit_at > 1) {
        return 0;
    }
    *x = ox + (*x - ox) * hit_at + hit_nx * 0.01;
    *y = oy + (*y - oy) * hit_at + hit_ny * 0.01;
    if (hit_nx != 0) {
        *vx = -*vx;
    } else {
        *vy = -*vy;
    }
    *vx = *vx * 0.98;
    *vy = *vy * 0.98;
    return 1;
}

/* soft ground shadow for a wall or ice block: two stacked rounded
 * rectangles offset down-left like the fighter shadows, so the edge reads
 * blurred. the shadow matches the block silhouette (square for ice). */
static void draw_block_shadow(double x, double y, double rx, double ry, double radius, double a) {
    double sa = shadow_alpha * 2.5 * clamp(a, 0, 1);
    if (sa <= 0.75) {
        return;
    }
    double blur = fmin(rx, ry) * 0.18 + 3;
    double bx = x - rx - shadow_off, by = y - ry + shadow_off;
    double w = rx * 2, h = ry * 2;
    unsigned outer = (unsigned)(int)(sa * 0.45 + 0.5);
    unsigned inner = (unsigned)(int)(sa * 0.75 + 0.5);
    if (outer >= 1) {
        roundrect(bx - blur, by - blur, w + blur * 2, h + blur * 2, radius + blur, (outer << 24) | 0x000000u);
    }
    if (inner >= 1) {
        roundrect(bx, by, w, h, radius, (inner << 24) | 0x000000u);
    }
}

/* 1 when the running ruby is beside any obstacle - an arena wall block, a
 * round ice block, or the arena edge (within RUBY_WALL_GAP px); *nx and
 * *ny receive the unit direction away from the closest obstacle. used for
 * the bright near-wall glow and the attack bounce. */
static double ruby_near_wall(double *nx, double *ny) {
    double px = player->x, py = player->y;
    double half = player->size;
    double best_gap = 1e18;
    double best_nx = 0, best_ny = 0;
    double best_idx = -1;
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        double cx, cy, dx, dy, d, gap;
        if (b->on == 0) {
            continue;
        }
        if (b->wall != 1) {
            /* round ice blocks are obstacles too. */
            dx = px - b->x;
            dy = py - b->y;
            d = sqrt(dx * dx + dy * dy);
            gap = d - b->r - half;
            if (d < 0.001) {
                dx = 1;
                dy = 0;
                d = 1;
            }
        } else {
            cx = clamp(px, b->x - b->rx, b->x + b->rx);
            cy = clamp(py, b->y - b->ry, b->y + b->ry);
            dx = px - cx;
            dy = py - cy;
            d = sqrt(dx * dx + dy * dy);
            gap = d - half;
            if (d < 0.001) {
                dx = px - b->x;
                dy = py - b->y;
                d = sqrt(dx * dx + dy * dy);
                if (d < 0.001) {
                    dx = 1;
                    dy = 0;
                    d = 1;
                }
                gap = 0 - half;
            }
        }
        if (gap < best_gap) {
            best_gap = gap;
            best_nx = dx / d;
            best_ny = dy / d;
            best_idx = i;
        }
    }
    if (px - half < best_gap) {
        best_idx = -1;
        best_gap = px - half;
        best_nx = 1;
        best_ny = 0;
    }
    if (battle_world_w() - half - px < best_gap) {
        best_idx = -1;
        best_gap = battle_world_w() - half - px;
        best_nx = -1;
        best_ny = 0;
    }
    if (py - half < best_gap) {
        best_idx = -1;
        best_gap = py - half;
        best_nx = 0;
        best_ny = 1;
    }
    if (battle_world_h() - half - py < best_gap) {
        best_idx = -1;
        best_gap = battle_world_h() - half - py;
        best_nx = 0;
        best_ny = -1;
    }
    ruby_wall_idx = best_idx;
    if (best_gap <= RUBY_WALL_GAP) {
        *nx = best_nx;
        *ny = best_ny;
        return 1;
    }
    return 0;
}

/* light blue, semi-transparent cube with a pale edge highlight. */
static void draw_ice(void) {
    int i;
    for (i = 0; i < ICE_MAX; i++) {
        IceBlock *b = &ice_blocks[i];
        unsigned a, edge, core;
        double inset;
        if (b->on == 0 || b->a <= 0.01) {
            continue;
        }
        if (b->wall == 1) {
            double w = b->rx * 2, h = b->ry * 2;
            double x = b->x - b->rx, y = b->y - b->ry;
            double radius = fmin(14, fmin(w, h) / 2);
            draw_block_shadow(b->x, b->y, b->rx, b->ry, radius, b->a);
            /* an opaque base ensures even transparent texture pixels cannot
             * show the arena. clip both texture and darkening to the corners. */
            roundrect(x, y, w, h, radius, 0xFF9AA8ADu);
            tex_region_round(x, y, SNOW_TEX, 0, 1, 0, 0, w, h, 0, 0, radius);
            roundrect(x, y, w, h, radius, 0x66000000u);
            /* real directional sunlight matching fighter cubes (top-right). */
            roundrect_sunlight(x, y, w, h, radius, 0.85 * b->a);
            continue;
        }
        a = (unsigned)(int)(0.42 * b->a * 255.0 + 0.5);
        edge = (unsigned)(int)(0.85 * b->a * 255.0 + 0.5);
        if (a < 1) {
            continue;
        }
        (void)core;
        (void)inset;
        draw_block_shadow(b->x, b->y, b->r, b->r, 10, b->a);
        if (ultra_graphics == 1 && winter_theme_on() == 1) {
            /* frosted-glass blur behind ice blocks in snowy ultra graphics mode. */
            double r = b->r;
            double x0 = b->x - r, y0 = b->y - r, d = r * 2;
            unsigned blur_outer = (unsigned)(int)(0.16 * b->a * 255.0 + 0.5);
            unsigned blur_mid = (unsigned)(int)(0.24 * b->a * 255.0 + 0.5);
            unsigned frost = (unsigned)(int)(0.34 * b->a * 255.0 + 0.5);
            unsigned sheen = (unsigned)(int)(0.26 * b->a * 255.0 + 0.5);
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
            /* soft blurred internal snow/ice band for translucent depth. */
            if (sheen > 0) {
                roundrect(x0 + 4, y0 + 4, d - 8, d * 0.42, 7, (sheen << 24) | 0xFFFFFFu);
            }
            roundrect_sunlight(x0, y0, d, d, 10, 0.95 * b->a);
            roundrect_outline(x0, y0, d, d, 10, 3, (edge << 24) | 0xE8F6FFu);
            continue;
        }
        roundrect(b->x - b->r, b->y - b->r, b->r * 2, b->r * 2, 10, (a << 24) | 0x9BD8F7u);
        roundrect_sunlight(b->x - b->r, b->y - b->r, b->r * 2, b->r * 2, 10, 0.95 * b->a);
        roundrect_outline(b->x - b->r, b->y - b->r, b->r * 2, b->r * 2, 10, 3, (edge << 24) | 0xE8F6FFu);
    }
}
