/* Cosmetic-only impacts: fixed pool, deterministic directions, no gameplay RNG. */
#define IMPACT_PARTICLES 160
typedef struct {
    double x, y, angle, half;
} ImpactBox;
typedef struct {
    double x, y, vx, vy, age, life, radius;
    ImpactBox target, source;
    int blood, puddle, source_kind, target_kind, stopped;
} ImpactParticle;
static ImpactParticle impact_particles[IMPACT_PARTICLES];
static unsigned impact_next, impact_serial;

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
/* Spawn one large ground blood puddle plus several smaller splatter drops
 * that fade in smoothly and linger for ~5 seconds, along with brief sparks. */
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
    unsigned serial = impact_serial++;
    for (int i = 0; i < 12; ++i) {
        ImpactParticle *p = &impact_particles[impact_next++ % IMPACT_PARTICLES];
        if (i == 0) {
            /* Main large ground blood puddle, fading in smoothly at the hit spot. */
            double off = edge * 0.45 + 4.0;
            p->x = x + dx * off;
            p->y = y + dy * off;
            p->vx = 0;
            p->vy = 0;
            p->age = 0;
            p->life = 5.0;
            p->radius = 12.5 + (double)(serial % 4u) * 1.0;
            p->blood = 1;
            p->puddle = 1;
            p->stopped = 1;
        } else if (i <= 6) {
            /* Companion smaller blood drops scattered gently around the puddle. */
            double slot = (double)(i - 1) / 5.0 - 0.5;
            double ang = slot * 1.55 + ((double)((serial * 31u + i * 17u) % 100u) / 100.0 - 0.5) * 0.35;
            double ca = cos(ang), sa = sin(ang);
            double out_x = dx * ca - dy * sa;
            double out_y = dx * sa + dy * ca;
            double radius = 3.6 + (double)((i + serial) % 3u) * 1.45;
            double start_off = edge * 0.72 + radius * 0.6;
            double spread = slot * target.half * 0.50;
            double speed = 58.0 + (double)((i * 23u + serial * 11u) % 58u);
            p->x = x + dx * start_off + tan_x * spread;
            p->y = y + dy * start_off + tan_y * spread;
            p->vx = out_x * speed;
            p->vy = out_y * speed;
            p->age = 0;
            p->life = 4.4 + (double)((i + serial) % 3u) * 0.4;
            p->radius = radius;
            p->blood = 1;
            p->puddle = 0;
            p->stopped = 0;
        } else {
            /* Short bright hit sparks drawn above fighters. */
            double slot = (double)(i - 7) / 4.0 - 0.5;
            double out_x = dx * cos(slot * 1.05) - dy * sin(slot * 1.05);
            double out_y = dx * sin(slot * 1.05) + dy * cos(slot * 1.05);
            double radius = 2.0 + (double)(i % 3u) * 0.45;
            double spread = slot * target.half * 0.42;
            double speed = 52.0 + (double)((i * 17u + serial * 11u) % 36u);
            p->x = x + dx * (edge + radius * 0.6) + tan_x * spread;
            p->y = y + dy * (edge + radius * 0.6) + tan_y * spread;
            p->vx = out_x * speed;
            p->vy = out_y * speed;
            p->age = 0;
            p->life = 0.36 + (double)(i % 3u) * 0.05;
            p->radius = radius;
            p->blood = 0;
            p->puddle = 0;
            p->stopped = 0;
        }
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
            double drag = fmax(0, 1 - step * 6.5);
            p->vx *= drag;
            p->vy *= drag;
            if (p->age >= 0.28 || p->vx * p->vx + p->vy * p->vy < 25.0) {
                p->vx = 0;
                p->vy = 0;
                p->stopped = 1;
            }
        } else {
            double drag = fmax(0, 1 - step * 3.2);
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
/* Ground blood puddles & splatter drops — rendered beneath fighters and shadows. */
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
            double r = p->radius * ((p->puddle ? 0.62 : 0.55) + (p->puddle ? 0.38 : 0.45) * grow);
            unsigned outer_a = (unsigned)(fade * (p->puddle ? 205 : 215) + 0.5);
            unsigned core_a = (unsigned)(fade * (p->puddle ? 225 : 230) + 0.5);
            unsigned glint_a = (unsigned)(fade * (p->puddle ? 75 : 105) + 0.5);
            if (outer_a > 0) {
                roundrect(p->x - r, p->y - r, r * 2, r * 2, r, (outer_a << 24) | 0x6E0E18u);
            }
            if (core_a > 0) {
                double cr = r * 0.78;
                roundrect(p->x - cr, p->y - cr, cr * 2, cr * 2, cr, (core_a << 24) | 0xB81828u);
            }
            if (glint_a > 0) {
                double gr = fmax(1.2, r * 0.28);
                roundrect(p->x - r * 0.38, p->y - r * 0.42, gr * 1.4, gr, gr * 0.5, (glint_a << 24) | 0xFFFFFFu);
            }
        }
    }
}
/* Brief hit sparks — rendered above fighters. */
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
