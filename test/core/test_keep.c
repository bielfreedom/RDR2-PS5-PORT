/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 theghostonline
 *
 * What the payload does with the core's packets while the game is open. */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>

static char g_said[8192];
static void logmsg(const char *level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include "../../src/keep.h"
static void logmsg(const char *level, const char *fmt, ...)
{
    size_t n = strlen(g_said);
    va_list ap;
    n += (size_t)snprintf(g_said + n, sizeof(g_said) - n, "%s:", level);
    va_start(ap, fmt), n += (size_t)vsnprintf(g_said + n, sizeof(g_said) - n, fmt, ap), va_end(ap);
    snprintf(g_said + n, sizeof(g_said) - n, "\n");
}

static int g_bad, g_all;
#define CHECK(ok) (g_all++, (ok) ? (void)0 : (g_bad++, (void)printf("FAIL line %d: %s\n", __LINE__, #ok)))

static char g_path[256];
static const char *file(void)
{
    static char s[20000];
    FILE *f = fopen(g_path, "r");
    if (!f)
        return "(none)";
    s[fread(s, 1, sizeof(s) - 1, f)] = 0;
    fclose(f);
    return s;
}
static void write_file(const char *s)
{
    FILE *f = fopen(g_path, "w");
    fputs(s, f), fclose(f);
}

static int g_open = 1, g_asked;
static int is_open(uint32_t pid) { return g_asked += pid == 77, g_open; }
static uint32_t g_buttons[4], g_questions;
static void buttons(uint32_t pid, uint32_t number) { CHECK(pid == 77 && g_questions < 4), g_buttons[g_questions++ & 3] = number; }
static int g_in;
static int g_numbers;
static void numbers(uint32_t pid) { g_numbers += pid == 77; }
static void *listening(void *arg) { return listen_core(g_in, g_path, 77, is_open, buttons, numbers), arg; }

int main(void)
{
    char dir[] = "/tmp/rdr2-keep-XXXXXX", other[300], big[20000], kept2[5000];
    if (!mkdtemp(dir))
        return 1;
    snprintf(g_path, sizeof(g_path), "%s/settings.ini", dir), snprintf(other, sizeof(other), "%s.new", g_path);

    CHECK(!keep_setting(g_path, "triggers=40") && !strcmp(file(), "(none)")); /* no file: none is made */
    write_file("# mine\nfps=60\n# triggers=1\ntriggers=100\nxtriggers=3\n\ntriggers=20\ngrassLod=2");
    CHECK(keep_setting(g_path, "triggers=40"));
    CHECK(!strcmp(file(), "# mine\nfps=60\n# triggers=1\ntriggers=40\nxtriggers=3\n\ngrassLod=2\n"));
    CHECK(keep_setting(g_path, "light_bar=0"));
    const char *const kept = "# mine\nfps=60\n# triggers=1\ntriggers=40\nxtriggers=3\n\ngrassLod=2\nlight_bar=0\n";
    CHECK(!strcmp(file(), kept));
    static const char *const no[] = {"fps=31", "fps=1", "stats=101", "fps=", "fps=600", "menu=0", "triggers", "triggers=", "triggers=x", "triggers=5x", "triggers=-1",
                                     "triggers=101", "triggers=99999999999999999999", "light_bar=1\nfps=30", "", "graphics=ultra"};
    for (unsigned i = 0; i < sizeof(no) / sizeof(no[0]); i++)
        CHECK(!keep_setting(g_path, no[i]) && !strcmp(file(), kept));
    CHECK(keep_setting(g_path, "fps=0") && strstr(file(), "# mine\nfps=0\n# triggers"));
    CHECK(keep_setting(g_path, "fps=30") && strstr(file(), "# mine\nfps=30\n# triggers"));
    CHECK(keep_setting(g_path, "dualsense_buttons=0") && strstr(file(), "light_bar=0\ndualsense_buttons=0\n"));
    CHECK(!keep_setting(g_path, "dualsense_buttons=no") && !keep_setting(g_path, "dualsense_buttons="));
    write_file(kept);
    /* the menu's own codes: as they are, up to KEPT long, nothing else */
    CHECK(keep_setting(g_path, "options=1a2b3c4d:5,ffffffff:-1") && keep_setting(g_path, "places=-1.5:2:3;") && keep_setting(g_path, "favourites="));
    CHECK(strstr(file(), "light_bar=0\noptions=1a2b3c4d:5,ffffffff:-1\nplaces=-1.5:2:3;\nfavourites=\n"));
    CHECK(keep_setting(g_path, "options=0:1") && strstr(file(), "\noptions=0:1\nplaces=") && !strstr(file(), "1a2b"));
    snprintf(kept2, sizeof(kept2), "%s", file());
    static const char *const bad[] = {"options=x", "options=1 2", "options=1\n", "options=1\nfps=30", "places=%n", "favourites=A", "options"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        CHECK(!keep_setting(g_path, bad[i]) && !strcmp(file(), kept2));
    char most[KEPT + 20] = "options=", back[KEPT];
    memset(most + 8, '7', KEPT), most[8 + KEPT] = 0;
    CHECK(!keep_setting(g_path, most) && !strcmp(file(), kept2)); /* one too many */
    most[8 + KEPT - 1] = 0;
    CHECK(keep_setting(g_path, most) && strstr(file(), most) && strlen(most) == 8 + KEPT - 1);
    CHECK(keep_code(back, "1:2,\r\n") && !strcmp(back, "1:2,")); /* a line as it is read back */
    CHECK(!keep_code(back, "1:2 \n") && !back[0] && !keep_code(back, "zz") && !back[0] && keep_code(back, "\n") && !back[0]);
    CHECK(access(other, F_OK)); /* nothing half written stays */
    memset(big, 'x', sizeof(big) - 1), big[sizeof(big) - 1] = 0, write_file(big);
    CHECK(!keep_setting(g_path, "triggers=40") && strlen(file()) == sizeof(big) - 1);

    /* the packets themselves */
    write_file("triggers=100\n");
    struct sockaddr_in at = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof(at);
    pthread_t thread;
    g_in = socket(AF_INET, SOCK_DGRAM, 0);
    bind(g_in, (struct sockaddr *)&at, size), getsockname(g_in, (struct sockaddr *)&at, &size);
    pthread_create(&thread, NULL, listening, NULL);
    const int out = socket(AF_INET, SOCK_DGRAM, 0);
    static const char *const packets[] = {"L the core runs", "L two\nlines %s", "S triggers=60", "S fps=50", "", "L", "S ", "X what",
                                          "Lno", "S triggers=70\nfps=60", "S options=1:2", "B 5", "B", "Bx", "P 1", "P", "P 2", "B 4294967295"};
    for (unsigned i = 0; i < sizeof(packets) / sizeof(packets[0]); i++)
        sendto(out, packets[i], strlen(packets[i]), 0, (struct sockaddr *)&at, sizeof(at));
    memset(big, 'y', 1500), big[0] = 'L', big[1] = ' ';
    sendto(out, big, 1500, 0, (struct sockaddr *)&at, sizeof(at)); /* longer than any of ours: cut, not lost */
    usleep(100000); /* less than the listener waits, so it asks once */
    g_open = 0;
    pthread_join(thread, NULL);
    CHECK(g_numbers == 2 && g_questions == 2 && g_buttons[0] == 5 && g_buttons[1] == 0xffffffffu);
    CHECK((g_asked == 1 || g_asked == 2) && !strcmp(file(), "triggers=60\noptions=1:2\n"));
    static const char said[] = "GAME:the core runs\nGAME:two?lines %s\nWARN:couldn't keep fps=50\n"
                               "WARN:couldn't keep triggers=70?fps=60\nGAME:yyyy";
    CHECK(!strncmp(g_said, said, sizeof(said) - 1));
    CHECK(strstr(g_said, "yyy\n") && strlen(strrchr(g_said, ':')) == 1 + (KEPT + 63 - 2) + 1);
    if (g_bad)
        printf("%s\n", g_said);
    remove(g_path), rmdir(dir);
    printf("%d/%d checks passed\n", g_all - g_bad, g_all);
    return g_bad != 0;
}
