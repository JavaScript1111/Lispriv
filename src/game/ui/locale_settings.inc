static const char *tr_language_mode_name(void) {
    return language == 1 ? "Язык: Русский" : "Language: English";
}

static const char *tr_music_volume(void) {
    return ds_concat(ds_concat(language == 1 ? "Громкость музыки: " : "Music volume: ",
                               ds_num_to_string(music_volume)), "%");
}

static const char *tr_hitboxes_toggle(void) {
    if (language == 1) {
        if (show_hitboxes == 1) {
            return "Хитбоксы: ВКЛ";
        }
        return "Хитбоксы: ВЫКЛ";
    }
    if (show_hitboxes == 1) {
        return "Hitboxes: ON";
    }
    return "Hitboxes: OFF";
}

static const char *tr_christmas_banner(void) {
    if (language == 1) {
        return "С Новым годом!";
    }
    return "Merry Christmas!";
}

/* standalone new year greeting shown on the lobby and over the battle. */
static const char *tr_new_year_greeting(void) {
    if (language == 1) {
        return "С Новым годом!";
    }
    return "Happy New Year!";
}

/* two themes in one button on the play screen: ordinary and new year (grey
 * while unavailable). the label always says which one is active. */
static const char *tr_theme_label(void) {
    double mode = active_theme_mode();
    if (language == 1) {
        if (mode == 1) {
            return winter_theme_on() == 1 ? "Тема: Новогодняя" : "Тема: Новогодняя (недоступна)";
        }
        return "Тема: Обычная";
    }
    if (mode == 1) {
        return winter_theme_on() == 1 ? "Theme: New Year" : "Theme: New Year (locked)";
    }
    return "Theme: Ordinary";
}

static const char *tr_ultra_graphics_toggle(void) {
    if (language == 1) {
        return ultra_graphics == 1 ? "Ультра графика: ВКЛ" : "Ультра графика: ВЫКЛ";
    }
    return ultra_graphics == 1 ? "Ultra Graphics: ON" : "Ultra Graphics: OFF";
}

