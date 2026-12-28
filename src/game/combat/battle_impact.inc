/* Cosmetic-only impacts: fixed pool, deterministic directions, no gameplay RNG. */
#define IMPACT_PARTICLES 72
typedef struct {
    double x, y, angle, half;
} ImpactBox;
typedef struct {
    double x, y, vx, vy, age, life, radius;
    ImpactBox target, source;
    int blood, source_kind, target_kind, stopped;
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
/* Spawn impact sparks and blood droplets directly on the hit-facing edge of
 * the target, flying outward in a symmetric fan along the impact direction. */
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
        int is_blood = i >= 5;
        double radius = is_blood ? (3.2 + (i % 3) * 0.9) : (2.0 + (i % 3) * 0.45);
        /* Even symmetric fan around the impact direction so droplets never
         * randomly jump to the left or right flank. */
        double slot = is_blood ? ((double)(i - 5) / 6.0 - 0.5) : ((double)i / 4.0 - 0.5);
        double spread = slot * target.half * (is_blood ? 0.55 : 0.40);
        double out_x = dx * cos(slot * 0.95) - dy * sin(slot * 0.95);
        double out_y = dx * sin(slot * 0.95) + dy * cos(slot * 0.95);
        double px = x + dx * (edge + radius * 0.6) + tan_x * spread;
        double py = y + dy * (edge + radius * 0.6) + tan_y * spread;
        ImpactParticle *p = &impact_particles[impact_next++ % IMPACT_PARTICLES];
        double speed = is_blood ? (58.0 + (double)((i * 19u + serial * 7u) % 52u))
                                : (46.0 + (double)((i * 17u + serial * 11u) % 36u));
        p->x = px; p->y = py;
        p->vx = out_x * speed;
        p->vy = out_y * speed;
        p->age = 0;
        p->life = is_blood ? (0.90 + (i % 3) * 0.14) : (0.42 + (i % 3) * 0.05);
        p->radius = radius; p->blood = is_blood; p->stopped = 0;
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
        double drag = fmax(0, 1 - step * (p->blood ? 2.4 : 3.2));
        p->vx *= drag;
        p->vy = p->vy * drag + (p->blood ? 90 * step : 0);
    }
}
static double impact_opacity(const ImpactParticle *p) {
    if (p->life <= 0 || p->age <= 0 || p->age >= p->life) return 0;
    double in = clamp(p->age / 0.04, 0, 1);
    double out = clamp((p->life - p->age) / (p->blood ? 0.36 : 0.22), 0, 1);
    in = in * in * (3 - 2 * in);
    out = out * out * (3 - 2 * out);
    return in * out;
}
static void draw_impact_particles(void) {
    for (int i = 0; i < IMPACT_PARTICLES; ++i) {
        ImpactParticle *p = &impact_particles[i];
        double fade = impact_opacity(p);
        if (fade <= 0) continue;
        unsigned a = (unsigned)(fade * (p->blood ? 235 : 225) + 0.5);
        if (a == 0) continue;
        double r = p->radius;
        rect(p->x-r, p->y-r, r*2, r*2, (a << 24) | (p->blood ? 0xC81D2Eu : 0xFFD58Bu));
        unsigned glint = (unsigned)(fade * (p->blood ? 165 : 230) + 0.5);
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
