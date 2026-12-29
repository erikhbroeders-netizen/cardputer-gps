/*
 * gps.c -- GPS voor de Cardputer Zero met een u-blox M8 ontvanger.
 *
 * Toont GPS-coordinaten, datum en tijd in een compact ncurses-venster
 * (44x8, passend op het 45x10-scherm van de Cardputer), met de titel
 * "GPS Cardputer" in een uitsparing in de bovenlijn.
 *
 * GPS-bron: een u-blox M8 (UBX-M8030) aan de USB-A poort van de
 * Cardputer.  Die poort werkt alleen in Host-mode (schuifschakelaar);
 * de ontvanger verschijnt dan als /dev/ttyACM0 en stuurt NMEA-regels
 * op 1 Hz.  Let op: bij het openen van de poort reset de M8 even
 * (boot-teksten $GNTXT...), daarna komt de data vanzelf op gang.
 *
 * De NMEA-parser (nmea_parse_rmc) controleert de checksum en verwerkt
 * $--RMC-regels van elke talker (GP, GN, ...).
 *
 * Simulatie: start met "./gps sim" voor een duidelijk gelabelde
 * nep-bron (handig zonder hardware).  Geef een ander apparaatpad op
 * als argument, bijv. "./gps /dev/ttyACM1".
 *
 * Bouwen:  make
 * Starten: ./gps            (echte GPS via /dev/ttyACM0)
 *          ./gps sim        (simulatie)
 * Stoppen: q of ESC
 */

#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include <ncurses.h>

#define GPS_DEVICE     "/dev/ttyACM0"
#define STALE_SECONDS  5       /* na zoveel seconden zonder RMC: verouderd */
#define REOPEN_SECONDS 2       /* zo vaak proberen we een ontbrekende poort */

/* Kleurparen volgens de voorkeur van de gebruiker. */
enum { PAIR_LABEL = 1, PAIR_OK, PAIR_WARN, PAIR_ERR };

/* Resultaat van nmea_parse_rmc(). */
enum { NMEA_IGNORED = 0, NMEA_FIX = 1, NMEA_NOFIX = 2 };

struct gps_state {
    int have_fix;
    double latitude;
    double longitude;
    int have_time;
    time_t utc;
    int simulated;          /* 1 = waarden komen uit de simulatie */
    int port_ok;            /* 1 = de seriele poort is open */
    int stale;              /* 1 = laatste data is verouderd */
    time_t last_rmc;        /* tijdstip van de laatste RMC-regel (ook V) */
    const char *device;     /* apparaatpad van de GPS-bron */
    const char *status;
};

struct gps_source {
    int sim_mode;
    const char *device;
    int fd;
    char line[160];         /* opvangbuffer voor een NMEA-regel */
    size_t len;
    time_t last_open_try;
    time_t last_sim;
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
 *
 * Geeft NMEA_FIX bij een geldige fix, NMEA_NOFIX bij een geldige regel
 * met status "V" (void: ontvanger zoekt nog), en NMEA_IGNORED bij een
 * ongeldige regel of een ander zinstype.  Bij NMEA_IGNORED en
 * NMEA_NOFIX blijft state ongemoeid.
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
        return NMEA_IGNORED;

    len = strlen(sentence);
    if (len >= sizeof buf)
        return NMEA_IGNORED;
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
        return NMEA_IGNORED;
    if (strlen(f[0]) < 3 || strcmp(f[0] + 2, "RMC") != 0)
        return NMEA_IGNORED;
    if (f[2][0] != 'A')
        return NMEA_NOFIX;          /* 'V' = void: nog geen fix */

    lat = nmea_to_degrees(f[3], f[4][0]);
    lon = nmea_to_degrees(f[5], f[6][0]);
    if (isnan(lat) || isnan(lon))
        return NMEA_IGNORED;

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
    return NMEA_FIX;
}

/*
 * Verwerk een complete NMEA-regel van de echte ontvanger.
 */
static void process_line(struct gps_state *state, const char *line)
{
    int r = nmea_parse_rmc(line, state);

    if (r == NMEA_FIX) {
        state->last_rmc = time(NULL);
        state->stale = 0;
        state->status = "GPS-ontvanger actief";
    } else if (r == NMEA_NOFIX) {
        state->last_rmc = time(NULL);
        state->have_fix = 0;
        state->stale = 0;
        state->status = "Zoekt satellieten...";
    }
    /* Andere regeltypes (TXT, GGA, GSV, ...) negeren we hier. */
}

/*
 * Open de seriele poort in raw mode, niet-blokkeerend.
 */
static int open_gps_port(const char *device)
{
    int fd = open(device, O_RDONLY | O_NOCTTY | O_NONBLOCK);
    struct termios tio;

    if (fd < 0)
        return -1;
    if (tcgetattr(fd, &tio) == 0) {
        cfmakeraw(&tio);
        (void)tcsetattr(fd, TCSANOW, &tio);
    }
    return fd;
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
 * verversing en parser goed te testen zijn.  Alleen actief met
 * "./gps sim"; het scherm labelt dit overal in geel als SIMULATIE.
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
 * GPS-bron: echte u-blox M8 via /dev/ttyACM0 (of "./gps sim").
 *
 * Leest niet-blokkeerend, verzamelt complete regels en voert die aan
 * de NMEA-parser.  Een ontbrekende poort wordt elke REOPEN_SECONDS
 * opnieuw geprobeerd; zonder RMC-regels langer dan STALE_SECONDS wordt
 * de data als verouderd gemarkeerd.
 */
static void gps_source_poll(struct gps_state *state, struct gps_source *src)
{
    time_t now = time(NULL);

    if (src->sim_mode) {
        char sentence[96];

        if (now == src->last_sim)
            return;
        src->last_sim = now;
        simulate_rmc(sentence, sizeof sentence, now);
        if (nmea_parse_rmc(sentence, state) == NMEA_FIX) {
            state->simulated = 1;
            state->port_ok = 1;
            state->last_rmc = now;
            state->status = "SIMULATIE (nep-data)";
        }
        return;
    }

    /* Echte seriele bron. */
    if (src->fd < 0) {
        if (now - src->last_open_try >= REOPEN_SECONDS) {
            src->last_open_try = now;
            src->fd = open_gps_port(src->device);
            src->len = 0;
        }
        if (src->fd < 0) {
            state->port_ok = 0;
            state->status = "GPS-poort niet gevonden";
            return;
        }
        state->port_ok = 1;
        if (state->last_rmc == 0)
            state->status = "Wachten op GPS-data...";
    }

    for (;;) {
        char buf[256];
        ssize_t n = read(src->fd, buf, sizeof buf);
        ssize_t i;

        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            break;                      /* even geen data */
        if (n <= 0) {
            /* Leesfout (bijv. ontvanger losgekoppeld): opnieuw proberen. */
            close(src->fd);
            src->fd = -1;
            state->port_ok = 0;
            state->status = "GPS-poort verloren";
            break;
        }
        for (i = 0; i < n; i++) {
            char c = buf[i];

            if (c == '\n') {
                if (src->len > 0) {
                    if (src->line[src->len - 1] == '\r')
                        src->len--;
                    src->line[src->len] = '\0';
                    process_line(state, src->line);
                    src->len = 0;
                }
            } else if (src->len < sizeof src->line - 1) {
                src->line[src->len++] = c;
            } else {
                src->len = 0;           /* regel te lang: weggooien */
            }
        }
    }

    /* Verouderde data detecteren. */
    if (state->last_rmc > 0 && now - state->last_rmc > STALE_SECONDS &&
        !state->stale) {
        state->stale = 1;
        state->status = "Data verouderd!";
    }
}

/*
 * Teken het kader met gewone ASCII-tekens (+, - en |).
 *
 * Bewust géén box()/ACS-line-drawing: de CLI-terminal van de
 * Cardputer kent die grafische tekens niet (ze verschijnen als
 * letters l, q, k, x, m, j).  Plain ASCII werkt op elk font.
 */
static void draw_frame(WINDOW *win, int W, int H)
{
    int i;

    mvwaddch(win, 0, 0, '+');
    mvwaddch(win, 0, W - 1, '+');
    mvwaddch(win, H - 1, 0, '+');
    mvwaddch(win, H - 1, W - 1, '+');
    for (i = 1; i < W - 1; i++) {
        mvwaddch(win, 0, i, '-');
        mvwaddch(win, H - 1, i, '-');
    }
    for (i = 1; i < H - 1; i++) {
        mvwaddch(win, i, 0, '|');
        mvwaddch(win, i, W - 1, '|');
    }
}

static void draw_screen(const struct gps_state *state)
{
    /* Het Cardputer-scherm is 45x10 tekens (stty size: "10 45"); het
     * venster is 44x8 zodat het ruim past. */
    const int W = 44;
    const int H = 8;
    int value_pair;
    WINDOW *win;

    /* Kleurkeuze: groen alleen bij een echte, verse fix. */
    if (state->simulated)
        value_pair = PAIR_WARN;
    else if (!state->port_ok)
        value_pair = PAIR_ERR;
    else if (state->stale)
        value_pair = PAIR_WARN;
    else
        value_pair = state->have_fix ? PAIR_OK : PAIR_WARN;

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
    draw_frame(win, W, H);

    /* Titel in een uitsparing in de bovenlijn, gecentreerd. */
    wattron(win, COLOR_PAIR(PAIR_LABEL) | A_BOLD);
    mvwprintw(win, 0, (W - 15) / 2, " GPS Cardputer ");
    wattroff(win, COLOR_PAIR(PAIR_LABEL) | A_BOLD);

    wattron(win, COLOR_PAIR(PAIR_LABEL));
    mvwprintw(win, 1, 2, "Status        :");
    mvwprintw(win, 2, 2, "Breedtegraad  :");
    mvwprintw(win, 3, 2, "Lengtegraad   :");
    mvwprintw(win, 4, 2, "Datum         :");
    mvwprintw(win, 5, 2, "Tijd (lok/UTC):");
    wattroff(win, COLOR_PAIR(PAIR_LABEL));

    wattron(win, COLOR_PAIR(value_pair));
    mvwprintw(win, 1, 18, "%.25s", state->status);
    if (state->have_fix) {
        mvwprintw(win, 2, 18, "%9.6f %s", fabs(state->latitude),
                  state->latitude >= 0.0 ? "NB" : "ZB");
        mvwprintw(win, 3, 18, "%9.6f %s", fabs(state->longitude),
                  state->longitude >= 0.0 ? "OL" : "WL");
    } else {
        mvwprintw(win, 2, 18, "(geen fix)");
        mvwprintw(win, 3, 18, "(geen fix)");
    }
    wattroff(win, COLOR_PAIR(value_pair));

    if (state->have_time) {
        struct tm local_tm;
        struct tm utc_tm;
        char buffer[32];

        localtime_r(&state->utc, &local_tm);
        gmtime_r(&state->utc, &utc_tm);
        strftime(buffer, sizeof buffer, "%d-%m-%Y", &local_tm);
        mvwprintw(win, 4, 18, "%s", buffer);
        strftime(buffer, sizeof buffer, "%H:%M:%S", &local_tm);
        mvwprintw(win, 5, 18, "%s / ", buffer);
        strftime(buffer, sizeof buffer, "%H:%M:%S", &utc_tm);
        wprintw(win, "%s", buffer);
    } else {
        mvwprintw(win, 4, 18, "-- -- ----");
        mvwprintw(win, 5, 18, "--:--:-- / --:--:--");
    }

    /* Waarschuwingsregel; blijft leeg als alles in orde is. */
    if (state->simulated) {
        wattron(win, COLOR_PAIR(PAIR_WARN));
        mvwprintw(win, 6, 2, "SIMULATIE - geen echte GPS!");
        wattroff(win, COLOR_PAIR(PAIR_WARN));
    } else if (!state->port_ok) {
        wattron(win, COLOR_PAIR(PAIR_ERR));
        mvwprintw(win, 6, 2, "GPS-poort niet gevonden!");
        wattroff(win, COLOR_PAIR(PAIR_ERR));
    } else if (state->stale) {
        wattron(win, COLOR_PAIR(PAIR_ERR));
        mvwprintw(win, 6, 2, "GEEN DATA - controleer GPS!");
        wattroff(win, COLOR_PAIR(PAIR_ERR));
    }

    /* Afsluithint in een uitsparing in de onderlijn, gecentreerd. */
    mvwprintw(win, H - 1, (W - 19) / 2, " q/ESC = afsluiten ");

    wnoutrefresh(win);
    doupdate();
    delwin(win);
}

int main(int argc, char **argv)
{
    struct gps_state state = {0};
    struct gps_source src = { .fd = -1, .device = GPS_DEVICE };
    int running = 1;

    /* Argumenten: "sim" voor simulatie, anders een apparaatpad. */
    if (argc > 1 && strcmp(argv[1], "sim") == 0)
        src.sim_mode = 1;
    else if (argc > 1)
        src.device = argv[1];

    state.device = src.device;
    state.status = src.sim_mode ? "SIMULATIE start..."
                                : "Wachten op GPS-data...";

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

    /* Eerste poll vóór het eerste scherm, zodat de beginstand klopt
     * (anders toont het eerste frame ten onrechte een poortfout). */
    gps_source_poll(&state, &src);
    draw_screen(&state);

    while (running) {
        int ch = getch();

        if (ch == 'q' || ch == 'Q' || ch == 27)
            running = 0;

        gps_source_poll(&state, &src);
        draw_screen(&state);
        napms(250);
    }

    if (src.fd >= 0)
        close(src.fd);
    endwin();
    return EXIT_SUCCESS;
}
