/*
 * gps.c -- GPS voor de Cardputer Zero, momenteel in SIMULATIE-modus.
 *
 * Toont GPS-coordinaten, datum en tijd in een compact ncurses-venster.
 *
 * BELANGRIJK: er is (nog) geen GPS-ontvanger in de Cardputer Zero
 * aangetroffen (onderzoek: niets op I2C, USB of /dev/ttyS0).  De
 * huidige GPS-bron is daarom een SIMULATIE: gps_source_poll()
 * genereert zelf nep-$GPRMC-regels die door dezelfde parser gaan als
 * straks de echte seriele data.  Alle getoonde waarden zijn nep-data;
 * dat staat ook op het scherm (geel "SIMULATIE").
 *
 * De NMEA-parser (nmea_parse_rmc) is echt en herbruikbaar voor een
 * latere seriele bron op /dev/ttyS0.  Gebruik nooit verzonnen
 * coordinaten buiten deze uitdrukkelijk gelabelde simulatie.
 *
 * Bouwen:  make
 * Starten: ./gps
 * Stoppen: q of ESC
 */

#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <ncurses.h>

/* Kleurparen volgens de voorkeur van de gebruiker. */
enum { PAIR_LABEL = 1, PAIR_OK, PAIR_WARN, PAIR_ERR };

struct gps_state {
    int have_fix;
    double latitude;
    double longitude;
    int have_time;
    time_t utc;
    int simulated;          /* 1 = waarden komen uit de simulatie */
    const char *status;
};

/*
 * Controleer de NMEA-checksum (XOR van alles tussen '$' en '*').
 */
static int nmea_checksum_ok(const char *s)
{
    unsigned char sum = 0;
    const char *star;
    unsigned int want;

    if (s[0] != '$')
        return 0;
    star = strchr(s, '*');
    if (star == NULL || strlen(star) < 3)
        return 0;
    for (s++; s < star; s++)
        sum ^= (unsigned char)*s;
    if (sscanf(star + 1, "%2x", &want) != 1)
        return 0;
    return sum == (unsigned char)want;
}

/*
 * Zet een NMEA-coordinaat ("ddmm.mmmm") plus halfrond om naar
 * decimale graden.  Geeft NAN bij een leeg/ongeldig veld.
 */
static double nmea_to_degrees(const char *field, char hemi)
{
    double raw, min;
    int whole;

    if (field == NULL || *field == '\0')
        return NAN;
    raw = strtod(field, NULL);
    whole = (int)(raw / 100.0);
    min = raw - whole * 100.0;
    if (min < 0.0 || min >= 60.0)
        return NAN;
    if (hemi == 'S' || hemi == 'W')
        return -(whole + min / 60.0);
    return whole + min / 60.0;
}

/*
 * Parseer een $--RMC-regel in state (elke talker: GP, GN, GL, ...).
 * Geeft 1 terug bij een geldige fix, 0 bij een ongeldige regel of
 * status "V" (void/geen fix).  Bij 0 blijft state ongemoeid.
 *
 * Formaat: $GPRMC,tijd,A,lat,N,lon,E,snelheid,koers,datum,,,A*hh
 */
static int nmea_parse_rmc(const char *sentence, struct gps_state *state)
{
    char buf[100];
    char *f[13];
    char *p;
    size_t len;
    int n = 0;
    int hh, mm, ss, d, mo, y;
    double lat, lon;
    struct tm tm = {0};

    if (!nmea_checksum_ok(sentence))
        return 0;

    len = strlen(sentence);
    if (len >= sizeof buf)
        return 0;
    memcpy(buf, sentence, len + 1);

    p = strchr(buf, '*');
    if (p != NULL)
        *p = '\0';

    /* Splits in velden op komma's; f[0] is de regelcode ("GPRMC"). */
    f[n++] = buf + 1;
    for (p = buf + 1; *p != '\0' && n < 13; p++) {
        if (*p == ',') {
            *p = '\0';
            f[n++] = p + 1;
        }
    }
    if (n < 10)
        return 0;
    if (strlen(f[0]) < 3 || strcmp(f[0] + 2, "RMC") != 0)
        return 0;
    if (f[2][0] != 'A')             /* 'V' = void: geen fix */
        return 0;

    lat = nmea_to_degrees(f[3], f[4][0]);
    lon = nmea_to_degrees(f[5], f[6][0]);
    if (isnan(lat) || isnan(lon))
        return 0;

    /* Datum en tijd (UTC) omzetten naar time_t. */
    if (sscanf(f[1], "%2d%2d%2d", &hh, &mm, &ss) == 3 &&
        sscanf(f[9], "%2d%2d%2d", &d, &mo, &y) == 3) {
        tm.tm_hour = hh;
        tm.tm_min = mm;
        tm.tm_sec = ss;
        tm.tm_mday = d;
        tm.tm_mon = mo - 1;
        tm.tm_year = (y >= 80) ? y : y + 100;   /* 80-99 = 1980-1999 */
        state->utc = timegm(&tm);
        state->have_time = 1;
    }

    state->latitude = lat;
    state->longitude = lon;
    state->have_fix = 1;
    return 1;
}

/*
 * Zet decimale graden om naar een NMEA-veld ("ddmm.mmmm") en zet het
 * halfrond in *hemi.  width is 2 voor breedte-, 3 voor lengtegraad.
 */
static void degrees_to_nmea(double deg, int width, char pos, char neg,
                            char *out, size_t out_size, char *hemi)
{
    double a = fabs(deg);
    int whole = (int)a;
    double min = (a - whole) * 60.0;

    /* Begrens expliciet, zodat de uitvoer altijd in out past. */
    if (whole < 0)
        whole = 0;
    if (whole > 180)
        whole = 180;
    if (min < 0.0 || min >= 60.0)
        min = 0.0;

    *hemi = (deg >= 0.0) ? pos : neg;
    snprintf(out, out_size, "%0*d%07.4f", width, whole, min);
}

/*
 * SIMULATIE -- geen echte GPS-data.
 *
 * Genereer een nep-$GPRMC-regel met correcte checksum.  De positie
 * beweegt in een cirkeltje van circa 50 m rond een vast punt, zodat
 * verversing en parser goed te testen zijn.  De regel gaat door
 * nmea_parse_rmc(), precies zoals straks echte seriele data.
 */
static void simulate_rmc(char *buf, size_t size, time_t now)
{
    struct tm tm;
    char lat_str[16], lon_str[16];
    char hemi_lat, hemi_lon;
    double lat, lon, course;
    unsigned char sum = 0;
    const char *p;
    int n;

    gmtime_r(&now, &tm);

    lat = 52.0 + 0.0005 * cos((double)now / 10.0);
    lon = 4.0 + 0.0005 * sin((double)now / 10.0);
    course = fmod((double)now / 10.0 * 180.0 / M_PI, 360.0);

    degrees_to_nmea(lat, 2, 'N', 'S', lat_str, sizeof lat_str, &hemi_lat);
    degrees_to_nmea(lon, 3, 'E', 'W', lon_str, sizeof lon_str, &hemi_lon);

    n = snprintf(buf, size,
                 "$GPRMC,%02d%02d%02d.00,A,%s,%c,%s,%c,0.5,%.1f,%02d%02d%02d,,,A",
                 tm.tm_hour, tm.tm_min, tm.tm_sec,
                 lat_str, hemi_lat, lon_str, hemi_lon, course,
                 tm.tm_mday, tm.tm_mon + 1, (tm.tm_year + 1900) % 100);
    if (n < 0 || (size_t)n >= size)
        return;

    for (p = buf + 1; *p != '\0'; p++)
        sum ^= (unsigned char)*p;
    snprintf(buf + n, size - (size_t)n, "*%02X\r\n", sum);
}

/*
 * GPS-bron: SIMULATIE (uitdrukkelijk geen echte ontvanger).
 *
 * Genereert maximaam een nep-regel per seconde en voert die aan de
 * echte NMEA-parser.  Vervang dit later door het lezen van de gekozen
 * hardware (bijv. /dev/ttyS0) en voer de regels aan dezelfde parser.
 */
static void gps_source_poll(struct gps_state *state)
{
    static time_t last_sim = 0;
    time_t now = time(NULL);
    char sentence[96];

    if (now == last_sim)
        return;
    last_sim = now;

    simulate_rmc(sentence, sizeof sentence, now);
    if (nmea_parse_rmc(sentence, state)) {
        state->simulated = 1;
        state->status = "SIMULATIE (nep-data)";
    }
}

static void draw_screen(const struct gps_state *state)
{
    /* Het Cardputer-scherm is 45x10 tekens (stty size: "10 45"); het
     * venster is 44x10 zodat het net met een marge past. */
    const int W = 44;
    const int H = 10;
    /* Een gesimuleerde fix is nooit "OK" (groen): geel = waarschuwing. */
    int value_pair = (state->have_fix && !state->simulated)
                         ? PAIR_OK : PAIR_WARN;
    WINDOW *win;

    erase();
    wnoutrefresh(stdscr);

    if (LINES < H || COLS < W) {
        mvprintw(0, 0, "Vergroot de terminal (min. %dx%d).", W, H);
        wnoutrefresh(stdscr);
        doupdate();
        return;
    }

    win = newwin(H, W, (LINES - H) / 2, (COLS - W) / 2);
    if (win == NULL)
        return;
    box(win, 0, 0);

    wattron(win, COLOR_PAIR(PAIR_LABEL) | A_BOLD);
    mvwprintw(win, 1, 2, "GPS Cardputer");
    wattroff(win, COLOR_PAIR(PAIR_LABEL) | A_BOLD);

    wattron(win, COLOR_PAIR(PAIR_LABEL));
    mvwprintw(win, 2, 2, "Status        :");
    mvwprintw(win, 3, 2, "Breedtegraad  :");
    mvwprintw(win, 4, 2, "Lengtegraad   :");
    mvwprintw(win, 5, 2, "Datum         :");
    mvwprintw(win, 6, 2, "Tijd (lok/UTC):");
    mvwprintw(win, 7, 2, "Fix           :");
    wattroff(win, COLOR_PAIR(PAIR_LABEL));

    wattron(win, COLOR_PAIR(value_pair));
    mvwprintw(win, 2, 16, "%.27s", state->status);
    if (state->have_fix) {
        mvwprintw(win, 3, 16, "%9.6f %s", fabs(state->latitude),
                  state->latitude >= 0.0 ? "NB" : "ZB");
        mvwprintw(win, 4, 16, "%9.6f %s", fabs(state->longitude),
                  state->longitude >= 0.0 ? "OL" : "WL");
        mvwprintw(win, 7, 16, "%s",
                  state->simulated ? "simulatie" : "geldig");
    } else {
        mvwprintw(win, 3, 16, "(geen fix)");
        mvwprintw(win, 4, 16, "(geen fix)");
        mvwprintw(win, 7, 16, "wachten...");
    }
    wattroff(win, COLOR_PAIR(value_pair));

    if (state->have_time) {
        struct tm local_tm;
        struct tm utc_tm;
        char buffer[32];

        localtime_r(&state->utc, &local_tm);
        gmtime_r(&state->utc, &utc_tm);
        strftime(buffer, sizeof buffer, "%d-%m-%Y", &local_tm);
        mvwprintw(win, 5, 16, "%s", buffer);
        strftime(buffer, sizeof buffer, "%H:%M:%S", &local_tm);
        mvwprintw(win, 6, 16, "%s / ", buffer);
        strftime(buffer, sizeof buffer, "%H:%M:%S", &utc_tm);
        wprintw(win, "%s", buffer);
    } else {
        mvwprintw(win, 5, 16, "-- -- ----");
        mvwprintw(win, 6, 16, "--:--:-- / --:--:--");
    }

    wattron(win, COLOR_PAIR(PAIR_WARN));
    if (state->simulated)
        mvwprintw(win, 8, 2, "SIMULATIE - geen echte GPS!");
    else
        mvwprintw(win, 8, 2, "GPS-bron nog te kiezen");
    wattroff(win, COLOR_PAIR(PAIR_WARN));

    /* Afsluithint op de onderste kaderlijn, om rijen te besparen. */
    mvwprintw(win, H - 1, 2, " q/ESC = afsluiten ");

    wnoutrefresh(win);
    doupdate();
    delwin(win);
}

int main(void)
{
    struct gps_state state = {0};
    int running = 1;

    state.status = "Nog geen GPS-data";

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);

    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(PAIR_LABEL, COLOR_CYAN, -1);
        init_pair(PAIR_OK, COLOR_GREEN, -1);
        init_pair(PAIR_WARN, COLOR_YELLOW, -1);
        init_pair(PAIR_ERR, COLOR_RED, -1);
    }

    draw_screen(&state);

    while (running) {
        int ch = getch();

        if (ch == 'q' || ch == 'Q' || ch == 27)
            running = 0;

        gps_source_poll(&state);
        draw_screen(&state);
        napms(250);
    }

    endwin();
    return EXIT_SUCCESS;
}
