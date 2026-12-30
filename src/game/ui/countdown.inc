/* days left until new year 2027 in votkinsk (utc+4), for the lobby npc dialogue.
 * the lobby itself no longer shows a countdown timer - it shows the new year
 * greeting right away - but the npc still says how many days are left. */

#define COUNTDOWN_YEAR 2027
#define COUNTDOWN_UTC_OFFSET (4L * 60L * 60L)
#define COUNTDOWN_MIN_CLOCK 1767225600L /* 2026-01-01t00:00:00z; earlier means an unset clock */

/* days from 1970-01-01 to a civil date (howard hinnant's days_from_civil). */
static double countdown_days_from_civil(long y, long m, long d) {
    long era, yoe, doy, doe;
    y = m <= 2 ? y - 1 : y;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (double)(era * 146097L + doe - 719468L);
}

/* 1 january 2027 at 00:00 in votkinsk, expressed as a utc epoch second. */
static long countdown_target(void) {
    return (long)(countdown_days_from_civil(COUNTDOWN_YEAR, 1, 1) * 86400.0) - COUNTDOWN_UTC_OFFSET;
}

/* remaining minutes, rounded up so the count never reaches zero before
 * midnight. it still changes only once a minute. */
static long countdown_minutes_left(long now) {
    long target;
    if (now < COUNTDOWN_MIN_CLOCK) {
        return -1;
    }
    target = countdown_target();
    if (now >= target) {
        return 0;
    }
    return (target - now + 59L) / 60L;
}

static long countdown_days_left(long now) {
    long left = countdown_minutes_left(now);
    if (left <= 0) {
        return 0;
    }
    return left / (24L * 60L);
}

/* the new year greeting at the top of the lobby, where the countdown timer
 * used to be. shown right away, no waiting for the date. */
static void draw_lobby_greeting(void) {
    if (game_state != ST_LOBBY) {
        return;
    }
    const char *greet = tr_new_year_greeting();
    double greet_y = 60;
    text_scaled(greet, ui_button_draw_x(lobby_label_x(text_ink_width(greet) * 0.7), greet_y), greet_y,
                christmas_gold + RGB(0, 0, 0), 0.7);
}
