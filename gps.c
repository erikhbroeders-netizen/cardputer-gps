/*
 * gps.c -- Cardputer GPS-projectbasis.
 *
 * Dit is bewust nog geen volledige GPS-implementatie.  Het programma
 * compileert met ncurses en toont een compact scherm voor de Cardputer.
 * De GPS-bron moet nog worden gekozen en aangesloten; zie AGENTS.md en
 * VIBE-PROJECT.md.  De oorspronkelijke uConsole-implementatie staat in
 * reference/gps-uconsole.c en wordt niet door de Makefile gebouwd.
 *
 * Bouwen:  make
 * Starten: ./gps
 * Stoppen: q of ESC
 */

#define _POSIX_C_SOURCE 200809L

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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
    const char *status;
};

/*
 * Vervang deze stub door de gekozen GPS-bron.
 *
 * Mogelijke richtingen, pas na overleg met de gebruiker:
 * - gpsd via het netwerk, met libgps;
 * - een seriele GPS op /dev/ttyS0, na controle van de hardware;
 * - een simulatie voor ontwikkeling zonder GPS-ontvanger.
 *
 * Werk de velden van state bij en zet status op een Nederlandse melding.
 * Gebruik geen verzonnen coordinaten in de echte GPS-modus.
 */
static void gps_source_poll(struct gps_state *state)
{
    (void)state;
    /* Opzettelijk leeg in deze projectbasis. */
}

static void draw_screen(const struct gps_state *state)
{
    const int W = 40;
    const int H = 15;
    int value_pair = state->have_fix ? PAIR_OK : PAIR_WARN;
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
    mvwprintw(win, 3, 2, "Status        :");
    mvwprintw(win, 4, 2, "Breedtegraad  :");
    mvwprintw(win, 5, 2, "Lengtegraad   :");
    mvwprintw(win, 7, 2, "Datum (lokaal):");
    mvwprintw(win, 8, 2, "Tijd (lokaal) :");
    mvwprintw(win, 9, 2, "Tijd (UTC)    :");
    mvwprintw(win, 11, 2, "Fix           :");
    wattroff(win, COLOR_PAIR(PAIR_LABEL));

    wattron(win, COLOR_PAIR(value_pair));
    mvwprintw(win, 3, 16, "%.21s", state->status);
    if (state->have_fix) {
        mvwprintw(win, 4, 16, "%9.6f %s", fabs(state->latitude),
                  state->latitude >= 0.0 ? "NB" : "ZB");
        mvwprintw(win, 5, 16, "%9.6f %s", fabs(state->longitude),
                  state->longitude >= 0.0 ? "OL" : "WL");
        mvwprintw(win, 11, 16, "geldig");
    } else {
        mvwprintw(win, 4, 16, "(geen fix)");
        mvwprintw(win, 5, 16, "(geen fix)");
        mvwprintw(win, 11, 16, "wachten...");
    }
    wattroff(win, COLOR_PAIR(value_pair));

    if (state->have_time) {
        struct tm local_tm;
        struct tm utc_tm;
        char buffer[32];

        localtime_r(&state->utc, &local_tm);
        gmtime_r(&state->utc, &utc_tm);
        strftime(buffer, sizeof buffer, "%d-%m-%Y", &local_tm);
        mvwprintw(win, 7, 16, "%s", buffer);
        strftime(buffer, sizeof buffer, "%H:%M:%S", &local_tm);
        mvwprintw(win, 8, 16, "%s", buffer);
        strftime(buffer, sizeof buffer, "%H:%M:%S", &utc_tm);
        mvwprintw(win, 9, 16, "%s", buffer);
    } else {
        mvwprintw(win, 7, 16, "-- -- ----");
        mvwprintw(win, 8, 16, "--:--:--");
        mvwprintw(win, 9, 16, "--:--:--");
    }

    wattron(win, COLOR_PAIR(PAIR_WARN));
    mvwprintw(win, 12, 2, "GPS-bron nog te kiezen");
    wattroff(win, COLOR_PAIR(PAIR_WARN));

    mvwprintw(win, 13, 2, "q/ESC = afsluiten");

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
