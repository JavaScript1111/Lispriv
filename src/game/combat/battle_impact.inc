/* Cosmetic-only impacts: fixed pool with isolated visual RNG (never touches gameplay rand()). */
#define IMPACT_PARTICLES 220
typedef struct {
    double x, y, angle, half;
} ImpactBox;
typedef struct {
    double x, y, vx, vy, age, life, radius, aspect_x, aspect_y, stop_at, drag;
    unsigned rgb_core, rgb_outer;
    ImpactBox target, source;
    int blood, puddle, source_kind, target_kind, stopped;
} ImpactParticle;
static ImpactParticle impact_particles[IMPACT_PARTICLES];
static unsigned impact_next, impact_serial;
static uint32_t impact_rng = 0x5EED1234u;

static double impact_rand01(void) {
    uint32_t x = impact_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    impact_rng = x ? x : 0x5EED1234u;
    return (double)(impact_rng & 0xFFFFFFu) / (double)0x1000000u;
}

static double impact_rand_range(double lo, double hi) {
    return lo + (hi - lo) * impact_rand01();
}

static void impact_reset(void) {
    memset(impact_particles, 0, sizeof(impact_particles));
    impact_next = impact_serial = 0;
}
static ImpactBox impact_box(double x, double y, double angle, double scale) {
    ImpactBox box = {x, y, sprite_a(angle), 25 * cube_scale * scale * 1.12};
    return box;
}
/* -3 = fixed snapshot, -2 = solo enemy, -1 = local, >=0 = online slot. */
static void impact_live_box(ImpactBox *box, int kind) {
    if (kind == -1 && player) {
        *box = impact_box(player->x, player->y, player->angle, player_scale);
    } else if (kind == -2 && enemy) {
        *box = impact_box(enemy->x, enemy->y, enemy->angle, enemy_scale);
    } else if (kind >= 0 && kind < max_players && game_state == ST_ONLINE) {
        double base = kind * remote_fields;
        if (arr_get(remotes, base) == 1)
            *box = impact_box(arr_get(remotes, base + 1), arr_get(remotes, base + 2),
                              arr_get(remotes, base + 3), player_scale);
    }
}
static void impact_box_local(const ImpactBox *b, double x, double y, double *lx, double *ly) {
    double c = cos(b->angle), s = sin(b->angle), dx = x - b->x, dy = y - b->y;
    *lx = c * dx + s * dy; *ly = -s * dx + c * dy;
}
static int impact_box_contains(const ImpactBox *b, double x, double y, double pad) {
    double lx, ly;
    impact_box_local(b, x, y, &lx, &ly);
    return fabs(lx) <= b->half + pad && fabs(ly) <= b->half + pad;
}
/* Segment against a rotated and expanded sprite; returns first entry time. */
static double impact_box_entry(const ImpactBox *b, double x0, double y0, double x1, double y1, double pad) {
    double ax, ay, bx, by, lo = 0, hi = 1, h = b->half + pad;
    impact_box_local(b, x0, y0, &ax, &ay);
    impact_box_local(b, x1, y1, &bx, &by);
    double a[2] = {ax, ay}, d[2] = {bx - ax, by - ay};
    for (int k = 0; k < 2; ++k) {
        if (fabs(d[k]) < 1e-9) {
            if (fabs(a[k]) > h) return 2;
        } else {
            double t0 = (-h - a[k]) / d[k], t1 = (h - a[k]) / d[k];
            if (t0 > t1) { double tmp = t0; t0 = t1; t1 = tmp; }
            lo = fmax(lo, t0); hi = fmin(hi, t1);
            if (lo > hi) return 2;
        }
    }
    return hi >= 0 && lo <= 1 ? lo : 2;
}
/* Spawn one large organic ground blood puddle plus a random scatter of
 * smaller splatter drops (varied count, size, spread, shape, shade and life
 * around ~5 seconds), along with brief hit sparks above fighters. */
static void impact_emit(double x, double y, double sx, double sy, double angle,
                        double scale, double source_scale, int source_kind, int target_kind) {
    ImpactBox target = impact_box(x, y, angle, scale);
    ImpactBox source = impact_box(sx, sy, 0, source_scale);
    impact_live_box(&source, source_kind);
    /* Unit vector pointing from target toward attacker (impact face). */
    double dx = sx - x, dy = sy - y, distance = sqrt(dx * dx + dy * dy);
    if (distance < 0.001) { dx = cos(angle); dy = sin(angle); }
    else { dx /= distance; dy /= distance; }
    double c = cos(target.angle), s = sin(target.angle);
    double front_x = c * dx + s * dy, front_y = -s * dx + c * dy;
    double edge = target.half / fmax(fabs(front_x), fabs(front_y));
    double tan_x = -dy, tan_y = dx;
    (void)impact_serial++;

    /* 1 main large blood puddle with random size, slight offset and oval shape. */
    {
        ImpactParticle *p = &impact_particles[impact_next++ % IMPACT_PARTICLES];
        double off = edge * impact_rand_range(0.28, 0.72) + impact_rand_range(2.0, 9.0);
        double side = impact_rand_range(-target.half * 0.35, target.half * 0.35);
        int shade = (int)(impact_rand01() * 3.0);
        p->x = x + dx * off + tan_x * side;
        p->y = y + dy * off + tan_y * side;
        p->vx = 0;
        p->vy = 0;
        p->age = 0;
        p->life = impact_rand_range(4.6, 5.8);
        p->radius = impact_rand_range(10.5, 17.5);
        p->aspect_x = impact_rand_range(0.84, 1.24);
        p->aspect_y = impact_rand_range(0.84, 1.24);
        p->stop_at = 0;
        p->drag = 0;
        p->rgb_outer = shade == 0 ? 0x5E0B14u : (shade == 1 ? 0x6E0E18u : 0x78101Bu);
        p->rgb_core = shade == 0 ? 0xA81424u : (shade == 1 ? 0xB81828u : 0xCA1F30u);
        p->blood = 1;
        p->puddle = 1;
        p->stopped = 1;
        p->target = target; p->source = source;
        p->source_kind = source_kind; p->target_kind = target_kind;
    }

    /* Random number (4..9) of scattered smaller droplets with varied spread & size. */
    int drop_count = 4 + (int)(impact_rand01() * 6.0);
    for (int i = 0; i < drop_count; ++i) {
        ImpactParticle *p = &impact_particles[impact_next++ % IMPACT_PARTICLES];
        double ang = impact_rand_range(-1.35, 1.35);
        double ca = cos(ang), sa = sin(ang);
        double out_x = dx * ca - dy * sa;
        double out_y = dx * sa + dy * ca;
        double radius = impact_rand_range(2.6, 8.2);
        double start_off = edge * impact_rand_range(0.35, 0.95) + radius * 0.5;
        double spread = impact_rand_range(-target.half * 0.55, target.half * 0.55);
        double speed = impact_rand_range(38.0, 148.0);
        int shade = (int)(impact_rand01() * 3.0);
        p->x = x + dx * start_off + tan_x * spread;
        p->y = y + dy * start_off + tan_y * spread;
        p->vx = out_x * speed;
        p->vy = out_y * speed;
        p->age = 0;
        p->life = impact_rand_range(3.9, 5.6);
        p->radius = radius;
        p->aspect_x = impact_rand_range(0.80, 1.30);
        p->aspect_y = impact_rand_range(0.80, 1.30);
        p->stop_at = impact_rand_range(0.16, 0.36);
        p->drag = impact_rand_range(5.2, 8.0);
        p->rgb_outer = shade == 0 ? 0x5C0A13u : (shade == 1 ? 0x6E0E18u : 0x7A101Cu);
        p->rgb_core = shade == 0 ? 0xA41322u : (shade == 1 ? 0xB81828u : 0xD02133u);
        p->blood = 1;
        p->puddle = 0;
        p->stopped = 0;
        p->target = target; p->source = source;
        p->source_kind = source_kind; p->target_kind = target_kind;
    }

    /* Random number (3..5) of short bright sparks above fighters. */
    int spark_count = 3 + (int)(impact_rand01() * 3.0);
    for (int i = 0; i < spark_count; ++i) {
        ImpactParticle *p = &impact_particles[impact_next++ % IMPACT_PARTICLES];
        double ang = impact_rand_range(-1.15, 1.15);
        double out_x = dx * cos(ang) - dy * sin(ang);
        double out_y = dx * sin(ang) + dy * cos(ang);
        double radius = impact_rand_range(1.8, 3.1);
        double spread = impact_rand_range(-target.half * 0.45, target.half * 0.45);
        double speed = impact_rand_range(44.0, 96.0);
        p->x = x + dx * (edge + radius * 0.6) + tan_x * spread;
        p->y = y + dy * (edge + radius * 0.6) + tan_y * spread;
        p->vx = out_x * speed;
        p->vy = out_y * speed;
        p->age = 0;
        p->life = impact_rand_range(0.30, 0.48);
        p->radius = radius;
        p->aspect_x = 1.0;
        p->aspect_y = 1.0;
        p->stop_at = 0;
        p->drag = 3.2;
        p->rgb_outer = 0;
        p->rgb_core = 0xFFD58Bu;
        p->blood = 0;
        p->puddle = 0;
        p->stopped = 0;
        p->target = target; p->source = source;
        p->source_kind = source_kind; p->target_kind = target_kind;
    }
}
static void impact_tick(void) {
    double step = clamp(dt, 0, 0.1);
    for (int i = 0; i < IMPACT_PARTICLES; ++i) {
        ImpactParticle *p = &impact_particles[i];
        if (p->life <= 0) continue;
        p->age += step;
        if (p->age >= p->life) { p->life = 0; continue; }
        if (p->stopped) continue;
        p->x += p->vx * step;
        p->y += p->vy * step;
        if (p->blood) {
            /* Splatter drops glide out briefly, then settle onto the ground. */
            double drag = fmax(0, 1 - step * p->drag);
            p->vx *= drag;
            p->vy *= drag;
            if (p->age >= p->stop_at || p->vx * p->vx + p->vy * p->vy < 25.0) {
                p->vx = 0;
                p->vy = 0;
                p->stopped = 1;
            }
        } else {
            double drag = fmax(0, 1 - step * p->drag);
            p->vx *= drag;
            p->vy *= drag;
        }
    }
}
static double impact_opacity(const ImpactParticle *p) {
    if (p->life <= 0 || p->age <= 0 || p->age >= p->life) return 0;
    double fade_in = p->puddle ? 0.38 : (p->blood ? 0.26 : 0.04);
    double fade_out = p->puddle ? 1.25 : (p->blood ? 1.10 : 0.22);
    double in = clamp(p->age / fade_in, 0, 1);
    double out = clamp((p->life - p->age) / fade_out, 0, 1);
    in = in * in * (3 - 2 * in);
    out = out * out * (3 - 2 * out);
    return in * out;
}
/* Ground blood puddles & splatter drops - rendered beneath fighters and shadows. */
static void draw_impact_blood(void) {
    for (int pass = 0; pass < 2; ++pass) {
        /* Draw big puddles first, smaller drops on top. */
        int want_puddle = pass == 0 ? 1 : 0;
        for (int i = 0; i < IMPACT_PARTICLES; ++i) {
            ImpactParticle *p = &impact_particles[i];
            if (!p->blood || p->puddle != want_puddle) continue;
            double fade = impact_opacity(p);
            if (fade <= 0) continue;
            double grow = clamp(p->age / (p->puddle ? 0.38 : 0.22), 0, 1);
            grow = grow * grow * (3 - 2 * grow);
            double scale = (p->puddle ? 0.62 : 0.55) + (p->puddle ? 0.38 : 0.45) * grow;
            double rx = p->radius * scale * p->aspect_x;
            double ry = p->radius * scale * p->aspect_y;
            double rr = fmin(rx, ry);
            unsigned outer_a = (unsigned)(fade * (p->puddle ? 205 : 215) + 0.5);
            unsigned core_a = (unsigned)(fade * (p->puddle ? 225 : 230) + 0.5);
            unsigned glint_a = (unsigned)(fade * (p->puddle ? 75 : 105) + 0.5);
            if (outer_a > 0) {
                roundrect(p->x - rx, p->y - ry, rx * 2, ry * 2, rr, (outer_a << 24) | p->rgb_outer);
            }
            if (core_a > 0) {
                double crx = rx * 0.78;
                double cry = ry * 0.78;
                roundrect(p->x - crx, p->y - cry, crx * 2, cry * 2, fmin(crx, cry), (core_a << 24) | p->rgb_core);
            }
            if (glint_a > 0) {
                double gr = fmax(1.2, rr * 0.28);
                roundrect(p->x - rx * 0.38, p->y - ry * 0.42, gr * 1.4, gr, gr * 0.5, (glint_a << 24) | 0xFFFFFFu);
            }
        }
    }
}
/* Brief hit sparks - rendered above fighters. */
static void draw_impact_particles(void) {
    for (int i = 0; i < IMPACT_PARTICLES; ++i) {
        ImpactParticle *p = &impact_particles[i];
        if (p->blood) continue;
        double fade = impact_opacity(p);
        if (fade <= 0) continue;
        unsigned a = (unsigned)(fade * 225 + 0.5);
        if (a == 0) continue;
        double r = p->radius;
        rect(p->x-r, p->y-r, r*2, r*2, (a << 24) | 0xFFD58Bu);
        unsigned glint = (unsigned)(fade * 230 + 0.5);
        if (glint) rect(p->x, p->y-r, r, fmax(1, r * 0.55), (glint << 24) | 0xFFFFFFu);
    }
}

/* Three ordinary punches, capped at 30% of max HP so fragile classes like
 * Azum (10 HP) do not trigger a red screen near full health. */
static double player_critical_hp(void) {
    return player && player->max_hp > 0 ? fmin(player->max_hp * 0.3, 3 * punch_damage) : 0;
}
static double player_low_hp_amount(void) {
    if (game_state != ST_SOLO && game_state != ST_ONLINE && game_state != ST_BOSS) return 0;
    double critical = player_critical_hp();
    if (critical <= 0 || player->hp <= 0) return 0;
    return clamp((2 * critical - player->hp) / critical, 0, 1);
}
