/*
 * test_gps.c -- tijdlike testharnas voor de NMEA-parser in gps.c.
 * Bouwt mee via: gcc -Wall -Wextra -O2 -o /tmp/test_gps test_gps.c -lncurses -lm
 * Wordt niet door de Makefile gebouwd en hoort niet in de repo.
 */
#define main gps_ui_main
#include "gps.c"
#undef main

static int failures = 0;

static void check(const char *naam, int cond)
{
    printf("%-45s %s\n", naam, cond ? "OK" : "MISLUKT");
    if (!cond)
        failures++;
}

int main(void)
{
    struct gps_state st = {0};
    char sim[96];
    time_t t;

    /* 1. Geldige RMC-regel (canonical voorbeeld uit de NMEA-docs). */
    check("geldige RMC wordt geaccepteerd",
          nmea_parse_rmc("$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n", &st) == 1);
    check("breedtegraad 48 07.038 N = 48.1173 NB",
          fabs(st.latitude - 48.1173) < 1e-4);
    check("lengtegraad 011 31.000 E = 11.516667 OL",
          fabs(st.longitude - 11.5166667) < 1e-4);
    check("tijd 12:35:19 UTC op 23-03-1994",
          st.have_time && st.utc == 764426119);

    /* 2. Corrupte checksum moet geweigerd worden. */
    {
        struct gps_state st2 = {0};
        check("corrupte checksum wordt geweigerd",
              nmea_parse_rmc("$GPRMC,123519.00,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6B\r\n", &st2) == 0);
        check("state blijft leeg na weigering", st2.have_fix == 0);
    }

    /* 3. Status V (void/geen fix) moet geweigerd worden. */
    {
        struct gps_state st3 = {0};
        /* zelf checksum berekend voor deze regel */
        const char *regel = "$GPRMC,123519.00,V,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W";
        char buf[96];
        unsigned char sum = 0;
        const char *p;
        for (p = regel + 1; *p; p++)
            sum ^= (unsigned char)*p;
        snprintf(buf, sizeof buf, "%s*%02X\r\n", regel, sum);
        check("status V (geen fix) wordt geweigerd",
              nmea_parse_rmc(buf, &st3) == 0 && st3.have_fix == 0);
    }

    /* 4. Zuid/west-halfrond moet negatief worden. */
    {
        struct gps_state st4 = {0};
        const char *regel = "$GNRMC,000000.00,A,3345.000,S,05830.000,W,0.0,0.0,010125,,,A";
        char buf[96];
        unsigned char sum = 0;
        const char *p;
        for (p = regel + 1; *p; p++)
            sum ^= (unsigned char)*p;
        snprintf(buf, sizeof buf, "%s*%02X\r\n", regel, sum);
        check("GNRMC met ZB/WL wordt geparsed",
              nmea_parse_rmc(buf, &st4) == 1);
        check("ZB/WL geeft negatieve coordinaten",
              st4.latitude < 0.0 && st4.longitude < 0.0);
        check("jaar 2025 wordt correct interpreted",
              st4.have_time && st4.utc == 1735689600);
    }

    /* 5. Round-trip: de simulatie moet door de eigen parser komen. */
    t = 1735689600; /* 01-01-2025 00:00:00 UTC */
    simulate_rmc(sim, sizeof sim, t);
    {
        struct gps_state st5 = {0};
        printf("simuleer: %s", sim);
        check("simulatie-regel heeft geldige checksum",
              nmea_checksum_ok(sim));
        check("simulatie-regel parseert als fix",
              nmea_parse_rmc(sim, &st5) == 1 && st5.have_fix);
        check("simulatie-tijd klopt met bron-tijd",
              st5.have_time && st5.utc == t);
        check("simulatie-positie rond 52 NB / 4 OL",
              fabs(st5.latitude - 52.0) < 0.001 &&
              fabs(st5.longitude - 4.0) < 0.001);
    }

    printf(failures ? "\n%d TEST(S) MISLUKT\n" : "\nALLE TESTS GESLAAGD\n",
           failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
