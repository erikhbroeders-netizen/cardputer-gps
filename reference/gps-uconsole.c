/*
 * gps.c -- Toon GPS-coordinaten, datum en tijd op het scherm.
 *
 * Leest de GPS-data van gpsd (localhost:2947) via libgps en toont
 * ze in een ncurses-venster. Werkt met de HackerGadgets AIO V2 GPS
 * op /dev/ttyS0 (via gpsd).
 *
 * Belangrijk: de AIO V2-module stuurt in binair (UBX) mode alleen
 * ECEF-coordinaten; gpsd leidt daar lat/lon uit af maar werkt die
 * niet elke seconde bij. Daarom leiden we lat/lon hier zelf af uit
 * de verse ECEF-data uit de ruwe TPV-JSON ("ecefx"/"ecefy"/"ecefz"),
 * zodat de coordinaten echt per seconde meeveranderen. De regel
 * "Nauwkeurig" toont "ecefpAcc" (ook vers; gpsd's eigen "eph" is
 * bevroren). Satellietaantallen kan gpsd bij deze module niet
 * doorgeven. Valt de ECEF-data weg (module terug in NMEA-mode, met
 * een dummy-positie 30/120), dan tonen we een waarschuwing in
 * plaats van ongecontroleerde coordinaten.
 *
 * Bouwen:  gcc -Wall -Wextra -O2 -o gps gps.c -lgps -lncurses -lm
 * Starten: ./gps
 * Stoppen: q of ESC
 */

#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <gps.h>
#include <ncurses.h>

#define GPSD_HOST "localhost"
#define GPSD_PORT "2947"

/* Kleurparen */
enum { PAIR_LABEL = 1, PAIR_OK, PAIR_WARN, PAIR_ERR };

/* Bijgehouden GPS-toestand (libgps wist de 'set'-masker niet zelf,
 * dus houden we zelf bij wat we al weten). */
struct gps_state {
    int      have_mode;
    int      mode;                 /* MODE_NO_FIX / MODE_2D / MODE_3D */
    int      have_latlon;
    double   lat, lon;             /* lat/lon zoals gpsd die rapporteert */
    int      have_time;
    time_t   utc;                  /* GPS-tijd (UTC) */
    int      have_eph;
    double   eph;                  /* nauwkeurigheid uit verse ECEF-data (m) */
    time_t   last_eph;
    int      have_ecef;
    double   ecef_x, ecef_y, ecef_z;
    time_t   last_ecef;            /* wanneer ECEF voor het laatst ververst */
};

/* ECEF (meters, WGS84) -> geodetische lat/lon (radialen) + hoogte (m) */
static void ecef_to_lla(double X, double Y, double Z,
                        double *lat, double *lon, double *h)
{
    const double a = 6378137.0;
    const double e2 = 6.69437999014e-3;
    double p, N, s, hh = 0.0, la;
    int i;

    *lon = atan2(Y, X);
    p = hypot(X, Y);
    la = atan2(Z, p * (1.0 - e2));
    for (i = 0; i < 10; i++) {
        s = sin(la);
        N = a / sqrt(1.0 - e2 * s * s);
        hh = p / cos(la) - N;
        la = atan2(Z, p * (1.0 - e2 * N / (N + hh)));
    }
    s = sin(la);
    N = a / sqrt(1.0 - e2 * s * s);
    hh = p / cos(la) - N;
    *lat = la;
    *h = hh;
}

/* Zoek "key":waarde in een gpsd-JSON-bericht en lever de double.
 * Geeft 0 terug als de key ontbreekt of de waarde geen getal is. */
static int json_double(const char *msg, const char *key, double *out)
{
    char pattern[32];
    const char *p;

    snprintf(pattern, sizeof pattern, "\"%s\":", key);
    p = strstr(msg, pattern);
    if (!p)
        return 0;
    p += strlen(pattern);
    if (p[0] != '-' && (p[0] < '0' || p[0] > '9'))
        return 0;               /* bv. null */
    *out = atof(p);
    return 1;
}

static void update_state(struct gps_state *st, struct gps_data_t *g,
                         const char *msg)
{
    if (g->set & MODE_SET) {
        st->mode = g->fix.mode;
        st->have_mode = 1;
    }
    if (g->set & LATLON_SET) {
        st->lat = g->fix.latitude;
        st->lon = g->fix.longitude;
        st->have_latlon = 1;
    }
    if ((g->set & TIME_SET) && g->fix.time.tv_sec != 0) {
        st->utc = (time_t)g->fix.time.tv_sec;
        st->have_time = 1;
    }
    /* Verse ECEF uit de ruwe TPV-JSON halen. libgps 3.22 vult fix.ecef
     * wel maar zet de ECEF_SET-vlag niet, en gpsd's eigen lat/lon is
     * verouderd -- vandaar dat we de JSON zelf parsen. Aanwezigheid
     * van "ecefx" in déze TPV betekent: verse ECEF-data. */
    if (strstr(msg, "\"class\":\"TPV\"")) {
        double x, y, z, acc;
        if (json_double(msg, "ecefx", &x) &&
            json_double(msg, "ecefy", &y) &&
            json_double(msg, "ecefz", &z)) {
            st->ecef_x = x;
            st->ecef_y = y;
            st->ecef_z = z;
            st->last_ecef = time(NULL);
            st->have_ecef = 1;
        }
        /* Nauwkeurigheid die bij de verse ECEF-data hoort (gpsd's eigen
         * "eph" is net zo verouderd als zijn lat/lon -- niet gebruiken). */
        if (json_double(msg, "ecefpAcc", &acc)) {
            st->eph = acc;
            st->last_eph = time(NULL);
            st->have_eph = 1;
        }
    }
    g->set = 0;   /* masker zelf wissen: bits gelden per lees-beurt */
}

static void draw_screen(const struct gps_state *st)
{
    const int W = 44, H = 15;
    double lat = 0.0, lon = 0.0, h = 0.0;
    int hebben_pos = 0, uit_ecef = 0, ecef_vers;
    int kleur;
    const char *waarschuwing = NULL;

    ecef_vers = st->have_ecef && (time(NULL) - st->last_ecef) < 3;

    if (ecef_vers) {
        /* Verse ECEF: zelf omrekenen naar lat/lon (elke seconde vers) */
        ecef_to_lla(st->ecef_x, st->ecef_y, st->ecef_z, &lat, &lon, &h);
        lat *= 180.0 / M_PI;
        lon *= 180.0 / M_PI;
        if (fabs(lat) <= 90.0 && fabs(lon) <= 180.0) {
            hebben_pos = 1;
            uit_ecef = 1;
        }
    }
    if (!hebben_pos && st->have_latlon && st->have_mode && st->mode >= MODE_2D) {
        /* Terugval: lat/lon zoals gpsd die rapporteert (kan verouderd zijn) */
        lat = st->lat;
        lon = st->lon;
        hebben_pos = 1;
    }

    kleur = (hebben_pos && uit_ecef) ? PAIR_OK : PAIR_WARN;

    if (hebben_pos && !uit_ecef) {
        if (fabs(lat - 30.0) < 1e-9 && fabs(lon - 120.0) < 1e-9)
            waarschuwing = "DUMMY-positie 30/120: NMEA-mode!";
        else
            waarschuwing = "Positie verouderd: geen verse UBX-data";
    } else if (!hebben_pos && st->have_mode) {
        waarschuwing = "Wachten op geldige positie...";
    }

    erase();
    wnoutrefresh(stdscr);

    if (LINES < H || COLS < W) {
        mvprintw(0, 0, "Vergroot het terminalvenster (min. %dx%d).", W, H);
        wnoutrefresh(stdscr);
        doupdate();
        return;
    }

    WINDOW *win = newwin(H, W, (LINES - H) / 2, (COLS - W) / 2);
    box(win, 0, 0);

    /* Titel */
    wattron(win, COLOR_PAIR(PAIR_LABEL) | A_BOLD);
    mvwprintw(win, 1, 2, "GPS");
    wattroff(win, COLOR_PAIR(PAIR_LABEL) | A_BOLD);

    /* Labels */
    wattron(win, COLOR_PAIR(PAIR_LABEL));
    mvwprintw(win,  3, 2, "Breedtegraad :");
    mvwprintw(win,  4, 2, "Lengtegraad  :");
    mvwprintw(win,  6, 2, "Datum        :");
    mvwprintw(win,  7, 2, "Tijd (lokaal):");
    mvwprintw(win,  8, 2, "Tijd (UTC)   :");
    mvwprintw(win, 10, 2, "Fix          :");
    mvwprintw(win, 11, 2, "Nauwkeurig   :");
    wattroff(win, COLOR_PAIR(PAIR_LABEL));

    /* Waarden: coordinaten */
    wattron(win, COLOR_PAIR(kleur));
    if (hebben_pos) {
        mvwprintw(win, 3, 16, "%9.6f %s", fabs(lat),
                  lat >= 0 ? "NB" : "ZB");
        mvwprintw(win, 4, 16, "%9.6f %s", fabs(lon),
                  lon >= 0 ? "OL" : "WL");
    } else {
        mvwprintw(win, 3, 16, "(geen fix)");
        mvwprintw(win, 4, 16, "(geen fix)");
    }

    /* Waarden: datum en tijd */
    if (st->have_time) {
        struct tm tm_loc, tm_utc;
        char buf[32];
        localtime_r(&st->utc, &tm_loc);
        gmtime_r(&st->utc, &tm_utc);
        strftime(buf, sizeof buf, "%d-%m-%Y", &tm_loc);
        mvwprintw(win, 6, 16, "%s", buf);
        strftime(buf, sizeof buf, "%H:%M:%S", &tm_loc);
        mvwprintw(win, 7, 16, "%s", buf);
        strftime(buf, sizeof buf, "%H:%M:%S", &tm_utc);
        mvwprintw(win, 8, 16, "%s", buf);
    } else {
        mvwprintw(win, 6, 16, "-- -- ----");
        mvwprintw(win, 7, 16, "--:--:--");
        mvwprintw(win, 8, 16, "--:--:--");
    }

    /* Waarden: fix-status en satellieten */
    if (st->have_mode) {
        const char *modes[] = { "onbekend", "geen fix", "2D", "3D" };
        if (st->mode >= MODE_NOT_SEEN && st->mode <= MODE_3D)
            mvwprintw(win, 10, 16, "%s", modes[st->mode]);
    } else {
        mvwprintw(win, 10, 16, "wachten...");
    }
    if (st->have_eph && (time(NULL) - st->last_eph) < 3)
        mvwprintw(win, 11, 16, "+/-%.1f m", st->eph);
    else
        mvwprintw(win, 11, 16, "--");
    wattroff(win, COLOR_PAIR(kleur));

    /* Waarschuwing (alleen als er een is) */
    if (waarschuwing) {
        wattron(win, COLOR_PAIR(PAIR_ERR) | A_BOLD);
        mvwprintw(win, 12, 2, "%.40s", waarschuwing);
        wattroff(win, COLOR_PAIR(PAIR_ERR) | A_BOLD);
    }

    /* Voettekst */
    mvwprintw(win, 13, 2, "Druk op q om af te sluiten");

    wnoutrefresh(win);
    doupdate();
    delwin(win);
}

int main(void)
{
    struct gps_data_t gpsdata;
    struct gps_state state;
    memset(&gpsdata, 0, sizeof gpsdata);
    memset(&state, 0, sizeof state);

    if (gps_open(GPSD_HOST, GPSD_PORT, &gpsdata) != 0) {
        fprintf(stderr, "Kan niet verbinden met gpsd op %s:%s.\n",
                GPSD_HOST, GPSD_PORT);
        fprintf(stderr, "Draait gpsd?  Check: systemctl status gpsd\n");
        return EXIT_FAILURE;
    }
    if (gps_stream(&gpsdata, WATCH_ENABLE | WATCH_JSON, NULL) == -1) {
        fprintf(stderr, "Kon de gpsd-stream niet starten.\n");
        gps_close(&gpsdata);
        return EXIT_FAILURE;
    }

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

    struct pollfd pfd = { .fd = gpsdata.gps_fd, .events = POLLIN };
    char msgbuf[2048];
    int running = 1;

    draw_screen(&state);   /* eerste frame: nog geen data */

    while (running) {
        int ch = getch();
        if (ch == 'q' || ch == 'Q' || ch == 27)
            running = 0;

        int pr = poll(&pfd, 1, 250);
        if (pr < 0) {
            endwin();
            perror("poll");
            gps_close(&gpsdata);
            return EXIT_FAILURE;
        }
        if (pr > 0) {
            if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
                endwin();
                fprintf(stderr, "Verbinding met gpsd verloren.\n");
                gps_close(&gpsdata);
                return EXIT_FAILURE;
            }
            if (pfd.revents & POLLIN) {
                int n = gps_read(&gpsdata, msgbuf, sizeof msgbuf);
                if (n == -1) {
                    endwin();
                    fprintf(stderr, "Leesfout bij gpsd.\n");
                    gps_close(&gpsdata);
                    return EXIT_FAILURE;
                }
                if (n > 0) {
                    update_state(&state, &gpsdata, msgbuf);
                    draw_screen(&state);
                }
            }
        }
    }

    endwin();
    gps_close(&gpsdata);
    return EXIT_SUCCESS;
}
