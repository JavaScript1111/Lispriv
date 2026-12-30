/* room directory listing, creation, and fnv-1a password verification. */
#define ROOM_NAME_MAX 24
#define ROOM_LIST_MAX 64

/* room meta (theme/seed) fetched from the room's meta.json. stored here
 * (engine layer) so the network code never writes game-layer globals; the
 * game reads it back through net_room_theme()/net_room_seed(). */
static double room_meta_theme;
static double room_meta_seed;
static double room_meta_ok;

#define ROOM_LIST_TIMEOUT_MS 28000
static struct {
    DSMutex lock;
    int status; /* 0 idle, 1 loading, 2 ok, 4 error */
    int count;
    unsigned generation;
    long long started_at;
    char names[ROOM_LIST_MAX][ROOM_NAME_MAX + 1];
} room_list = {.lock = DS_MUTEX_INIT};

static struct {
    DSMutex lock;
    int status; /* 0 idle, 1 busy, 2 ok, 3 wrong/needed password, 4 exists, 5 error, 6 bad name */
} room_prep = {.lock = DS_MUTEX_INIT};

static int room_name_valid(const char *name) {
    size_t i, n;
    if (!name)
        return 0;
    n = strlen(name);
    if (n < 1 || n > ROOM_NAME_MAX)
        return 0;
    for (i = 0; i < n; i++) {
        char c = name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

/* hash room password as lowercase fnv-1a hex. */
static void room_pass_hash(const char *pass, char *out, size_t cap) {
    unsigned h = 2166136261u;
    const unsigned char *p = (const unsigned char *)(pass ? pass : "");
    while (*p) {
        h ^= *p++;
        h *= 16777619u;
    }
    if (!pass || !*pass)
        h = 0;
    snprintf(out, cap, "%08x", h);
}

static int parse_room_names(const char *json, char (*out)[ROOM_NAME_MAX + 1], int max_out) {
    const char *p;
    int count = 0;
    if (!json || !out || max_out <= 0)
        return 0;
    p = skip_ws(json);
    if (!p || *p != '{')
        return 0;
    for (p = skip_ws(p + 1); p && *p && *p != '}' && count < max_out;) {
        const char *kend = skip_str(p);
        size_t kl;
        if (!kend)
            break;
        kl = (size_t)(kend - p - 2);
        if (kl >= ROOM_NAME_MAX + 1)
            kl = ROOM_NAME_MAX;
        memcpy(out[count], p + 1, kl);
        out[count][kl] = 0;
        if (room_name_valid(out[count]))
            count++;
        p = skip_ws(kend);
        if (*p != ':')
            break;
        p = skip_ws(p + 1);
        p = skip_val(p);
        if (!p)
            break;
        p = skip_ws(p);
        if (p && *p == ',')
            p = skip_ws(p + 1);
    }
    return count;
}

typedef struct {
    char base[URL];
    unsigned generation;
} RoomListJob;

static void room_list_fail_current(void) {
    ds_mutex_lock(room_list.lock);
    room_list.generation++;
    room_list.status = 4;
    room_list.count = 0;
    room_list.started_at = 0;
    ds_mutex_unlock(room_list.lock);
}

static int room_list_job_current(unsigned generation) {
    int current;
    ds_mutex_lock(room_list.lock);
    current = room_list.generation == generation && room_list.status == 1;
    ds_mutex_unlock(room_list.lock);
    return current;
}

static void *room_list_job(void *arg) {
    RoomListJob *job = (RoomListJob *)arg;
    char url[URL], resp[16384];
    char names[ROOM_LIST_MAX][ROOM_NAME_MAX + 1];
    int code, count, i;
    snprintf(url, sizeof(url), "%s/rooms.json?shallow=true", job->base);
    code = fb_http("GET", url, NULL, resp, sizeof(resp));
    /* retry once on transient transport or 5xx errors while the generation
     * watchdog bounds total loading time. */
    if ((code == 0 || code == 408 || code == 429 || (code >= 500 && code < 600)) &&
        room_list_job_current(job->generation)) {
        sleep_ms(250);
        if (room_list_job_current(job->generation)) {
            code = fb_http("GET", url, NULL, resp, sizeof(resp));
        }
    }
    count = code == 200 ? parse_room_names(resp, names, ROOM_LIST_MAX) : -1;
    ds_mutex_lock(room_list.lock);
    /* a timed-out or superseded request must not revive stale ui state. */
    if (room_list.generation == job->generation && room_list.status == 1) {
        if (count >= 0) {
            room_list.count = count;
            for (i = 0; i < count; i++)
                snprintf(room_list.names[i], sizeof(room_list.names[i]), "%s", names[i]);
            room_list.status = 2;
        } else {
            room_list.status = 4;
            room_list.count = 0;
        }
        room_list.started_at = 0;
    }
    ds_mutex_unlock(room_list.lock);
    free(job);
    return NULL;
}

void net_roomlist_fetch(const char *url) {
    const char *base = (url && *url) ? url : net.base;
    RoomListJob *job;
    DSThread t;
    if (net_local_profile_active() == 1 || !base || !*base) {
        room_list_fail_current();
        return;
    }
    job = (RoomListJob *)malloc(sizeof(*job));
    if (!job) {
        room_list_fail_current();
        return;
    }
    snprintf(job->base, sizeof(job->base), "%s", base);
    ds_mutex_lock(room_list.lock);
    room_list.generation++;
    job->generation = room_list.generation;
    room_list.status = 1;
    room_list.count = 0;
    room_list.started_at = now_ms();
    ds_mutex_unlock(room_list.lock);
    t = ds_thread_start(room_list_job, job);
    if (t) {
        ds_thread_detach(t);
    } else {
        unsigned generation = job->generation;
        free(job);
        ds_mutex_lock(room_list.lock);
        if (room_list.generation == generation) {
            room_list.status = 4;
            room_list.count = 0;
            room_list.started_at = 0;
        }
        ds_mutex_unlock(room_list.lock);
    }
}

double net_roomlist_status(void) {
    double s;
    ds_mutex_lock(room_list.lock);
    if (room_list.status == 1 && room_list.started_at > 0 &&
        now_ms() - room_list.started_at >= ROOM_LIST_TIMEOUT_MS) {
        room_list.generation++;
        room_list.status = 4;
        room_list.count = 0;
        room_list.started_at = 0;
    }
    s = (double)room_list.status;
    ds_mutex_unlock(room_list.lock);
    return s;
}

double net_roomlist_count(void) {
    double n;
    ds_mutex_lock(room_list.lock);
    n = (double)room_list.count;
    ds_mutex_unlock(room_list.lock);
    return n;
}

const char *net_roomlist_name(double idx) {
    static char ret[ROOM_NAME_MAX + 1];
    int i = (int)idx;
    ds_mutex_lock(room_list.lock);
    if (i < 0 || i >= room_list.count)
        ret[0] = 0;
    else
        snprintf(ret, sizeof(ret), "%s", room_list.names[i]);
    ds_mutex_unlock(room_list.lock);
    return ret;
}

static void room_prep_set(int status) {
    ds_mutex_lock(room_prep.lock);
    room_prep.status = status;
    ds_mutex_unlock(room_prep.lock);
}

/* return connected room name, or empty string when offline. */
const char *net_current_room(void) {
    static char ret[ROOM_NAME_MAX + 1];
    lock();
    snprintf(ret, sizeof(ret), "%s", net.room);
    unlock();
    return ret;
}

double net_room_prep_status(void) {
    double s;
    ds_mutex_lock(room_prep.lock);
    s = (double)room_prep.status;
    ds_mutex_unlock(room_prep.lock);
    return s;
}

void net_room_prep_reset(void) { room_prep_set(0); }

/* load a room's theme and obstacle seed from its meta.json. called once when a
 * battle starts so every client in the room shares the same theme and the same
 * permanent obstacle layout. returns 1 on success, 0 if the meta is missing or
 * malformed (the caller then falls back to the defaults). */
double net_room_load_meta(const char *base, const char *name) {
    char url[URL], resp[1024];
    const char *b = (base && *base) ? base : net.base;
    room_meta_ok = 0;
    if (!b || !*b || !name || !*name) {
        return 0;
    }
    snprintf(url, sizeof(url), "%s/rooms/%s/meta.json", b, name);
    int code = fb_http("GET", url, NULL, resp, sizeof(resp));
    if (code != 200 || resp[0] == 0 || strcmp(resp, "null") == 0) {
        return 0;
    }
    double t = num(resp, "t", 0);
    double s = num(resp, "s", 0);
    if (t < 0 || t > 2) t = 0;
    if (s < 0 || s > 999999) s = 0;
    room_meta_theme = t;
    room_meta_seed = s;
    room_meta_ok = 1;
    return 1;
}

double net_room_theme(void) { return room_meta_theme; }
double net_room_seed(void) { return room_meta_seed; }

typedef struct {
    char base[URL];
    char name[ROOM_NAME_MAX + 1];
    char pass[64];
    int create;
    double theme;
    double seed;
} RoomPrepJob;

static void *room_prep_job(void *arg) {
    RoomPrepJob *job = (RoomPrepJob *)arg;
    char url[URL], resp[1024], ph[16], want[16], owner[LOGIN_NICK_MAX + 1];
    int code;
    snprintf(url, sizeof(url), "%s/rooms/%s/meta.json", job->base, job->name);
    code = fb_http("GET", url, NULL, resp, sizeof(resp));
    if (job->create) {
        if (code == 200 && resp[0] && strcmp(resp, "null") != 0) {
            room_prep_set(4); /* already exists */
        } else if (code != 200 && code != 404) {
            room_prep_set(5);
        } else {
            char body[BODY], eowner[LOGIN_NICK_MAX * 2 + 4];
            room_pass_hash(job->pass, ph, sizeof(ph));
            lg_lock();
            snprintf(owner, sizeof(owner), "%s", lg.session_nick);
            lg_unlock();
            if (!owner[0])
                snprintf(owner, sizeof(owner), "%s", "player");
            json_escape(owner, eowner, sizeof(eowner));
            snprintf(body, sizeof(body), "{\"owner\":\"%s\",\"ph\":\"%s\",\"w\":\"%s\"}", eowner,
                     job->pass[0] ? ph : "", net_write_secret());            code = fb_http("PUT", url, body, NULL, 0);
            if (code == 200) {
                room_prep_set(2);
            } else {
                room_prep_set(5);
            }
        }
    } else {
        if (code == 200 && resp[0] && strcmp(resp, "null") != 0) {
            strv(resp, "ph", want, sizeof(want));
            if (want[0]) {
                room_pass_hash(job->pass, ph, sizeof(ph));
                room_prep_set(strcmp(ph, want) == 0 ? 2 : 3);
            } else {
                room_prep_set(2);
            }
        } else if (code == 404) {
            room_prep_set(2);
        } else {
            room_prep_set(5);
        }
    }
    memset(job->pass, 0, sizeof(job->pass));
    free(job);
    return NULL;
}

void net_room_prepare(const char *url, const char *name, const char *pass, double create, double theme, double seed) {
    const char *base = (url && *url) ? url : net.base;
    RoomPrepJob *job;
    DSThread t;
    if (net_local_profile_active() == 1) {
        room_prep_set(5);
        return;
    }
    if (!room_name_valid(name)) {
        room_prep_set(6);
        return;
    }
    if (!base || !*base) {
        room_prep_set(5);
        return;
    }
    room_prep_set(1);
    job = (RoomPrepJob *)malloc(sizeof(*job));
    if (!job) {
        room_prep_set(5);
        return;
    }
    snprintf(job->base, sizeof(job->base), "%s", base);
    snprintf(job->name, sizeof(job->name), "%s", name);
    snprintf(job->pass, sizeof(job->pass), "%s", pass ? pass : "");
    job->create = create ? 1 : 0;
    job->theme = theme;
    job->seed = seed;
    t = ds_thread_start(room_prep_job, job);
    if (t)
        ds_thread_detach(t);
    else {
        free(job);
        room_prep_set(5);
    }
}
