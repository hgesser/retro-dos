// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ctest.c: tests the C library and shows what the program receives. An ordinary
// C program with main(argc, argv)

#include <bdos.h>
#include <ctype.h>
#include <dir.h>
#include <errno.h>
#include <getopt.h>
#include <glob.h>
#include <io.h>
#include <libgen.h>
#include <math.h>
#include <netname.h>
#include <nls.h>
#include <process.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>

static int tests = 0, failures = 0;

static void check(int ok, const char *what)
{
    tests++;
    if (ok) return;
    failures++;
    printf("  ERROR: %s\n", what);
}

#define CHECK(x) check((x) != 0, #x)

// ---- Initialized pointers, need the relocations ----

static int twice(int n)  { return 2 * n; }
static int square(int n) { return n * n; }

static int number = 42;
static int *const number_pointer = &number;
static const struct { const char *name; int (*function)(int); } table[] = {
    { "double", twice }, { "square", square },
};
static FILE *output = stdout;

static void test_pointers(void)
{
    static const char *words[] = { "one", "two", "three" };
    volatile int i = 0;                 // or the compiler needs no pointers
    CHECK(strcmp(words[i + 2], "three") == 0);
    CHECK(*number_pointer == 42);
    CHECK(strcmp(table[i + 1].name, "square") == 0);
    CHECK(table[i].function(21) == 42 && table[i + 1].function(7) == 49);
    CHECK(output == stdout);
}

// ---- printf and numbers ----

#define FORMAT(expected, ...) do {                                     \
        char buf[200];                                                 \
        int n = snprintf(buf, sizeof buf, __VA_ARGS__);                \
        tests++;                                                       \
        if (strcmp(buf, expected) != 0 || n != (int)strlen(expected)) { \
            failures++;                                                \
            printf("  ERROR: [%s] instead of [%s]\n", buf, expected);      \
        }                                                              \
    } while (0)

static void test_format(void)
{
    FORMAT("-5 7 ff FF 17", "%d %u %x %X %o", -5, 7u, 255u, 255u, 15u);
    FORMAT("[   42][42   ][00042]", "[%5d][%-5d][%05d]", 42, 42, 42);
    FORMAT("[+3][ 3][  +3][-0003]", "[%+d][% d][%+4d][%05d]", 3, 3, 3, -3);
    FORMAT("0xff 0 010", "%#x %#x %#o", 255u, 0u, 8u);
    FORMAT("[ 007][]", "[%4.3d][%.0d]", 7, 0);
    FORMAT("[  abc][abc  ][ab]", "[%5s][%-5s][%.2s]", "abc", "abc", "abc");
    FORMAT("[   7][7   ]", "[%*d][%*d]", 4, 7, -4, 7);
    FORMAT("x 100%", "%c %d%%", 'x', 100);
    FORMAT("-9223372036854775808", "%ld", -9223372036854775807L - 1);
    FORMAT("18446744073709551615", "%lu", ~0UL);
    FORMAT("-1 65535 -1", "%hd %hu %hhd", (short)-1, (unsigned short)65535,
           (signed char)-1);
    FORMAT("-2147483648", "%d", -2147483647 - 1);

    char small[5];
    CHECK(snprintf(small, sizeof small, "%s", "abcdefg") == 7);
    CHECK(strcmp(small, "abcd") == 0);

    char *end;
    CHECK(strtol("  -123abc", &end, 10) == -123 && strcmp(end, "abc") == 0);
    CHECK(strtol("0x1F", 0, 0) == 31 && strtol("017", 0, 0) == 15);
    errno = 0;
    CHECK(strtol("99999999999999999999", 0, 10) == 0x7FFFFFFFFFFFFFFFL);
    CHECK(errno == ERANGE);
    char buf[70];
    CHECK(strcmp(itoa(-10, buf, 10), "-10") == 0);
    CHECK(strcmp(itoa(-1, buf, 16), "ffffffff") == 0);

    int a = 0, b = 0;
    char name[20] = "", rest[20] = "";
    CHECK(sscanf("12:0034 abc-9", "%d:%d %[a-z]%s", &a, &b, name, rest) == 4);
    CHECK(a == 12 && b == 34 && !strcmp(name, "abc") && !strcmp(rest, "-9"));
    CHECK(sscanf("x", "%d", &a) == 0 && sscanf("", "%d", &a) == EOF);
}

static void test_float(void)
{
    FORMAT("3.141593 -0.50 [  2.0]", "%f %.2f [%5.1f]", M_PI, -0.5, 2.0);
    FORMAT("1.500000e+10 1.5E-07", "%e %.1E", 1.5e10, 1.5e-7);
    FORMAT("0.0001 1e-05 100000 1e+06", "%g %g %g %g", 1e-4, 1e-5, 1e5, 1e6);
    FORMAT("0.10000000000000001", "%.17g", 0.1);
    FORMAT("0 2 2 10.0", "%.0f %.0f %.0f %.1f", 0.5, 1.5, 2.5, 9.96);
    FORMAT("[-01.5][+1.5 ][inf]", "[%05.1f][%-+5.1f][%g]", -1.5, 1.5, HUGE_VAL);
    FORMAT("1.7976931348623157e+308", "%.17g", 1.7976931348623157e308);
    FORMAT("5.5181095748972427e-138", "%.17g", 5.5181095748972427e-138);

    char *end;
    CHECK(strtod(" -12.5e-1x", &end) == -1.25 && *end == 'x');
    CHECK(strtod("9007199254740993", 0) == 9007199254740992.0);
    CHECK(strtod("4.9e-324", 0) > 0 && isinf(strtod("1e999", 0)));
    double x;
    float y;
    CHECK(sscanf("2.5 -1e3", "%f %lf", &y, &x) == 2 && y == 2.5f && x == -1e3);

    volatile double two = 2;            // otherwise the compiler already does
                                        // the calculation
    CHECK(sqrt(two) == M_SQRT2 && pow(two, 10) == 1024 && log(two) == M_LN2);
    CHECK(fabs(sin(M_PI / 6) - 0.5) < 1e-15 && cos(two - 2) == 1);
    CHECK(4 * atan(two / 2) == M_PI && exp(two - 2) == 1);
    CHECK(floor(-1.5 * two + 0.5) == -3 && round(two + 0.5) == 3);
    CHECK(fmod(7, two + 1) == 1 && frexp(two * 4, &(int){ 0 }) == 0.5);

    jmp_buf here;
#ifdef __TINYC__                            // never uses these registers
    volatile double after = two * 21;
    if (setjmp(here) == 0) longjmp(here, 1);
#else
    // longjmp must also restore registers d8 to d15
    register double kept asm("d8") = two * 21;
    asm volatile("" : "+w"(kept));
    if (setjmp(here) == 0) {
        asm volatile("fmov d8, xzr" : : : "d8");
        longjmp(here, 1);
    }
    double after;
    asm volatile("fmov %d0, d8" : "=w"(after));
#endif
    CHECK(after == 42);
}

static void test_strings(void)
{
    char s[40] = "Retro";
    strcat(s, "-DOS");
    CHECK(strlen(s) == 9 && strcmp(s, "Retro-DOS") == 0);
    CHECK(strchr(s, 'o') == s + 4 && strrchr(s, 'x') == 0);
    CHECK(strchr(s, 0) == s + 9);
    CHECK(strstr(s, "DOS") == s + 6 && strstr(s, "dos") == 0);
    CHECK(stricmp(s, "RETRO-dos") == 0 && strnicmp(s, "RETxx", 3) == 0);
    CHECK(strcmp("a", "b") < 0 && strcmp("\xE0", "a") > 0);
    memmove(s + 2, s, 9);
    CHECK(memcmp(s, "ReRetro-DOS", 11) == 0);
    memmove(s, s + 2, 9);
    CHECK(memcmp(s, "Retro-DOS", 9) == 0);
    strcpy(s, ",a,,b c,");
    CHECK(!strcmp(strtok(s, ", "), "a") && !strcmp(strtok(0, ", "), "b"));
    CHECK(!strcmp(strtok(0, ", "), "c") && strtok(0, ", ") == 0);
    strncpy(s, "ab", 5);
    CHECK(s[2] == 0 && s[4] == 0);
    CHECK(toupper('z') == 'Z' && isspace('\t') && !isalpha('1'));
}

// ---- Memory, sorting, jumps ----

static int compare(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static void test_memory(void)
{
    static char *p[300];
    int ok = 1;
    for (int round = 0; round < 3; round++) {       // write patterns,
        for (int i = 0; i < 300; i++) {             // fill gaps
            if (p[i]) continue;
            p[i] = malloc(i * 7 + 1);
            if (p[i]) memset(p[i], i, i * 7 + 1);
            else ok = 0;
        }
        for (int i = 0; i < 300; i++)
            for (int k = 0; p[i] && k < i * 7 + 1; k++)
                if (p[i][k] != (char)i) ok = 0;
        for (int i = round; i < 300; i += 3) {
            free(p[i]);
            p[i] = 0;
        }
    }
    check(ok, "malloc: blocks overlap");
    char *r = malloc(10);
    strcpy(r, "stays");
    r = realloc(r, 50000);
    CHECK(r && strcmp(r, "stays") == 0);
    free(r);
    for (int i = 0; i < 300; i++) free(p[i]);

    CHECK(malloc(1UL << 40) == 0 && errno == ENOMEM);
    char *big = malloc(1500000);                    // everything free again?
    CHECK(big != 0);
    free(big);
    // Many small blocks, together more than the 2 MB of the program
    char **many = malloc(5000 * sizeof *many);
    int count = 0, same = 1;
    for (; count < 5000 && (many[count] = malloc(1000)); count++)
        memset(many[count], count, 1000);
    CHECK(count == 5000);
    for (int i = 0; i < count; i++)
        same &= many[i][0] == (char)i && many[i][999] == (char)i;
    CHECK(same);
    for (int i = 0; i < count; i++) free(many[i]);
    free(many);
    // More than the 2 MB of the program, this comes from function 48h
    big = malloc(100000000);
    CHECK(big != 0);
    if (big) {
        big[0] = 1;
        big[99999999] = 2;
        CHECK(big[0] == 1 && big[99999999] == 2);
        free(big);
        char *again = malloc(100000000);
        CHECK(again == big);
        free(again);
    }
    int *zero = calloc(1000, sizeof(int));
    CHECK(zero && zero[0] == 0 && zero[999] == 0);
    free(zero);
}

static void test_sort(void)
{
    static int n[1000];
    int ok = 1;
    srand(1);
    for (int i = 0; i < 1000; i++) n[i] = rand() % 500;
    qsort(n, 1000, sizeof n[0], compare);
    for (int i = 1; i < 1000; i++)
        if (n[i - 1] > n[i]) ok = 0;
    check(ok, "qsort");
    int key = n[700], missing = 1000;
    int *found = bsearch(&key, n, 1000, sizeof n[0], compare);
    CHECK(found && *found == key);
    CHECK(bsearch(&missing, n, 1000, sizeof n[0], compare) == 0);
}

static jmp_buf target;

static void inner(void) { longjmp(target, 5); }
static void outer(void) { inner(); }

static void test_jump(void)
{
    volatile int before = 3;
    int r = setjmp(target);
    if (r == 0) {
        before = 4;
        outer();
    }
    CHECK(r == 5 && before == 4);
}

// ---- Files ----

static void no_signal(int number) { output = number == SIGTERM ? stderr : 0; }

// What came later than the rest of the library
static void test_more(void)
{
    char s[40] = "one,,two", path[] = "c:\\dir/name.txt\\", *rest = s;
    CHECK(!strcmp(strsep(&rest, ","), "one") && !strcmp(strsep(&rest, ","), "")
          && !strcmp(strsep(&rest, ","), "two") && !strsep(&rest, ","));
    strcpy(s, " a  b");
    CHECK(!strcmp(strtok_r(s, " ", &rest), "a") && !strcmp(strtok_r(0, " ", &rest), "b")
          && !strtok_r(0, " ", &rest));
    CHECK(strlcpy(s, "abcdef", 4) == 6 && !strcmp(s, "abc") && strlcat(s, "xyz", 6) == 6
          && !strcmp(s, "abcxy") && strnlen(s, 3) == 3);
    CHECK(strcasestr("Retro-DOS", "dos") && !strcasestr("Retro", "x"));
    CHECK(!strcmp(stpcpy(stpcpy(s, "ab"), "cd") - 4, "abcd") && !memmem("abc", 3, "bd", 2));
    CHECK(!strcmp(basename(path), "name.txt") && !strcmp(dirname(path), "c:\\dir"));
    strcpy(path, "file");
    CHECK(!strcmp(basename(path), "file") && !strcmp(dirname(path), "."));

    char *words[] = { "x", "-ab", "3", "-c", "--size=7", "--all", "-z", "rest", 0 };
    static const struct option longer[] = {
        { "size", required_argument, 0, 's' }, { "all", no_argument, 0, 'A' }, { 0, 0, 0, 0 },
    };
    optind = 1;
    opterr = 0;
    CHECK(getopt(8, words, "ab:c") == 'a' && getopt(8, words, "ab:c") == 'b'
          && !strcmp(optarg, "3") && getopt(8, words, "ab:c") == 'c');
    CHECK(getopt_long(8, words, "", longer, 0) == 's' && !strcmp(optarg, "7")
          && getopt_long(8, words, "", longer, 0) == 'A');
    CHECK(getopt(8, words, "a") == '?' && optopt == 'z' && getopt(8, words, "a") == -1
          && optind == 7);

    CHECK(signal(SIGTERM, no_signal) == SIG_DFL && raise(SIGTERM) == 0 && output == stderr);
    output = stdout;
    CHECK(signal(SIGINT, no_signal) == SIG_DFL && signal(SIGINT, SIG_DFL) == no_signal);

    volatile double eight = 8;
    CHECK(log2(eight) == 3 && exp2(eight) == 256 && cbrt(eight) == 2 && lrint(eight / 3) == 3);
    CHECK(fabs(asinh(sinh(eight)) - 8) < 1e-14 && fabs(acosh(cosh(eight)) - 8) < 1e-14
          && fabs(atanh(tanh(eight / 8)) - 1) < 1e-15 && log1p(eight * 1e-20) == 8e-20);
    CHECK(remainder(eight, 3) == -1 && remainder(10, 4 + eight - 8) == 2
          && remainder(6, eight / 2) == -2 && hypotf(3, 4) == 5 && fdim(eight, 5) == 3);

    CHECK(setenv("NEW", "1", 1) == 0 && getenv("new") && unsetenv("NEW") == 0 && !getenv("NEW"));
    uint64_t start = net_micros();
    usleep(30000);
    uint64_t passed = net_micros() - start;
    CHECK(passed >= 30000 && passed < 60000);
    CHECK(atoll("-5") == -5 && lldiv(7, 2).rem == 1 && random() >= 0);

    int a = 0, b = 0;
    double x = 0;
    FILE *f = fopen("ctest.tmp", "w");
    fprintf(f, "12 0x1f 2.5e1km\n%0300d\nlast", 7);
    fclose(f);
    f = fopen("ctest.tmp", "r");
    CHECK(fscanf(f, "%d %i %lf", &a, &b, &x) == 3 && a == 12 && b == 31 && x == 25);
    CHECK(fgetc(f) == 'k');
    char *line = 0;
    size_t size = 0;
    CHECK(getline(&line, &size, f) == 2 && !strcmp(line, "m\n"));
    CHECK(getline(&line, &size, f) == 301 && line[299] == '7');
    CHECK(getline(&line, &size, f) == 4 && getline(&line, &size, f) == -1);
    free(line);
    fclose(f);
    remove("ctest.tmp");
    f = popen("echo popen works", "r");
    CHECK(f && fgets(s, sizeof s, f) && !strcmp(s, "popen works\n") && pclose(f) == 0);
    f = popen("sort > ctest.tmp", "w");
    CHECK(f && fputs("b\na\n", f) >= 0 && pclose(f) == 0);
    f = fopen("ctest.tmp", "r");
    CHECK(f && fgetc(f) == 'a' && fclose(f) == 0);
    fclose(fopen("ctest1.tmp", "w"));
    glob_t g;
    CHECK(glob("ctest*.tm?", 0, 0, &g) == 0 && g.gl_pathc == 2
          && !strcmp(g.gl_pathv[1], "ctest1.tmp"));
    globfree(&g);
    CHECK(glob("ctest*.nix", 0, 0, &g) == GLOB_NOMATCH);
    remove("ctest.tmp");
    remove("ctest1.tmp");
    CHECK(sscanf("-7x", "%d%c", &a, s) == 2 && a == -7 && *s == 'x');
    CHECK(sscanf("1ex", "%lf%s", &x, s) == 2 && x == 1 && !strcmp(s, "ex"));
}

static void test_files(void)
{
    static const char name[] = "ctest.$$$";
    char line[80];
    FILE *f = fopen(name, "w");
    CHECK(f != 0);
    if (!f) return;
    for (int i = 0; i < 500; i++) fprintf(f, "Count %d\n", i);
    CHECK(fclose(f) == 0);

    f = fopen(name, "rb");                  // the disk has \r\n
    CHECK(fread(line, 1, 9, f) == 9 && memcmp(line, "Count 0\r\n", 9) == 0);
    fseek(f, 0, SEEK_END);
    CHECK(ftell(f) == 10 * 9 + 90 * 10 + 400 * 11);
    fclose(f);

    f = fopen(name, "r");
    int count = 0, ok = 1;
    long middle = 0;
    while (fgets(line, sizeof line, f)) {
        char expected[80];
        sprintf(expected, "Count %d\n", count);
        if (strcmp(line, expected) != 0) ok = 0;
        if (++count == 250) middle = ftell(f);
    }
    check(ok, "lines come back differently");
    CHECK(count == 500 && feof(f) && !ferror(f));
    fseek(f, middle, SEEK_SET);
    CHECK(fgets(line, sizeof line, f) && !strcmp(line, "Count 250\n"));
    CHECK(ungetc('X', f) == 'X' && fgetc(f) == 'X' && fgetc(f) == 'C');
    fclose(f);

    f = fopen(name, "a");
    fputs("Done\n", f);
    fclose(f);
    f = fopen(name, "r+b");                 // reading and writing mixed
    fseek(f, -6, SEEK_END);
    CHECK(fgetc(f) == 'D');
    fputc('N', f);
    CHECK(fgetc(f) == 'n');
    fseek(f, -6, SEEK_END);
    CHECK(fread(line, 1, 10, f) == 6 && memcmp(line, "DNne\r\n", 6) == 0);
    fclose(f);

    f = fopen(name, "wb");
    fputs("abc\x1A" "def", f);
    fclose(f);
    f = fopen(name, "r");                   // Ctrl-Z ends a text
    CHECK(fread(line, 1, 80, f) == 3);
    fclose(f);

    CHECK(rename(name, "ctest2.$$$") == 0 && fopen(name, "r") == 0);
    CHECK(errno == ENOENT);
    CHECK(remove("ctest2.$$$") == 0 && remove("ctest2.$$$") != 0);

    // Do not start a damaged program, see program.h. This one has the right
    // header, but the file is shorter than it says
    static const char damaged[32] = "0000RETRODOS\1\0\0\0\0\1\0\0\0\1";
    f = fopen("ctest.$$$", "wb");
    fwrite(damaged, 1, sizeof damaged, f);
    fclose(f);
    CHECK(spawnl(P_WAIT, "ctest.$$$", "ctest.$$$", NULL) == -1);
    CHECK(errno == ENOEXEC);
    remove("ctest.$$$");
    CHECK(spawnl(P_WAIT, "ctest.$$$", "ctest.$$$", NULL) == -1);
    CHECK(errno == ENOENT);
}

static void test_time(void)
{
    time_t t = 951782400;                           // 2000-02-29
    struct tm *d = localtime(&t);
    CHECK(d->tm_year == 100 && d->tm_mon == 1 && d->tm_mday == 29);
    CHECK(d->tm_wday == 2 && d->tm_yday == 59);
    CHECK(mktime(d) == t);
    t = 1767225599;                                 // end of 2025
    CHECK(strcmp(ctime(&t), "Wed Dec 31 23:59:59 2025\n") == 0);
    CHECK(time(0) > t);
}

static void goodbye(void)
{
    printf("See you soon.\n");
}

// ---- Languages ----

static void test_languages(void)
{
    char date[11], *old = getenv("LANG"), before[32];
    snprintf(before, sizeof before, "%s", old ? old : "");

    setenv("LANG", "", 1);
    CHECK(strcmp(strerror(ENOENT), "File not found") == 0);
    CHECK(strcmp(nls_date(date, 2026, 1, 2), "2026-01-02") == 0);
    CHECK(nls_answer('Y') == 'y' && nls_answer('j') == 0);
    setenv("LANG", "xx", 1);                // there is no such language
    CHECK(strcmp(strerror(ENOENT), "File not found") == 0);

    setenv("LANG", "de_DE", 1);
    if (access("a:\\dos\\de.mo", 0) == 0) {
        CHECK(strcmp(strerror(EINVAL), "Ungültige Angabe") == 0);
        CHECK(strcmp(gettext("no such text"), "no such text") == 0);
        CHECK(strcmp(nls_date(date, 2026, 1, 2), "02.01.2026") == 0);
        int v[3] = { 2, 1, 2026 };
        nls_date_order(v, 0);
        CHECK(v[0] == 2026 && v[1] == 1 && v[2] == 2);
        CHECK(nls_decimal() == ',' && nls_thousands() == '.');
        CHECK(nls_answer('J') == 'y' && nls_answer('k') == 's');
    }
    setenv("LANG", before, 1);
}

// ---- Two cores ----

#define ROUNDS 40

// Work with memory, files, directories and numbers with a decimal point, and look whether
// everything stays as it was. Two programs do this at the same time, each with its own
// file and directory. Returns the number of errors
static int work(int who)
{
    char dir[16], name[16], path[80];
    int errors = 0;
    sprintf(dir, "ctest%d.dir", who);
    sprintf(name, "ctest%d.tmp", who);
    mkdir(dir);
    if (chdir(dir) != 0) return 1000;
    for (int round = 0; round < ROUNDS; round++) {
        size_t size = 3000 + 777 * ((round + who) % 9);
        uint8_t *a = malloc(size), *b = malloc(size);
        double sum = 0;
        if (!a || !b) return 1000;
        for (size_t i = 0; i < size; i++) a[i] = i * 7 + round * 13 + who * 101;
        for (int i = 1; i < 20000; i++) sum += 1.0 / i * who;
        errors += fabs(sum - who * 10.480678217) > 0.0001;

        FILE *f = fopen(name, "wb");
        if (!f || fwrite(a, 1, size, f) != size) errors++;
        if (f) errors += fclose(f) != 0;
        f = fopen(name, "rb");
        if (!f || fread(b, 1, size, f) != size || memcmp(a, b, size) != 0) errors++;
        if (f) fclose(f);
        if (!getcwd(path, sizeof path) || !strstr(path, dir)) errors++;
        errors += remove(name) != 0;
        free(a);
        free(b);
    }
    chdir("..");
    errors += rmdir(dir) != 0;
    return errors;
}

static uint64_t calculate(void)         // returns microseconds
{
    static volatile uint32_t result;
    uint64_t start = net_micros();
    uint32_t x = 1;
    for (int i = 0; i < 50000000; i++) x = x * 1664525 + 1013904223;
    result = x;
    (void)result;
    return net_micros() - start;
}

static void test_cores(const char *program)
{
    struct core_info info;
    if ((int64_t)bdos_call2(0x124, 1, (uint64_t)&info) != 0) {
        check(0, "second core");
        return;
    }
    if (info.running) {
        printf("The second core is busy, no test\n");
        return;
    }
    printf("Testing with two cores ...\n");
    uint64_t alone = calculate();
    int64_t result = bdos_call3(0x123, (uint64_t)program, (uint64_t)"/core", 0);
    check(result == 0, "start a program on the second core");
    if (result != 0) return;
    check((int64_t)bdos_call3(0x123, (uint64_t)program, (uint64_t)"/core", 0) == ERR_ACCESS,
          "only one program there");
    uint64_t together = calculate();
    check(work(1) == 0, "files and memory on the first core");
    do bdos_call2(0x124, 1, (uint64_t)&info);
    while (info.running);
    check(info.code == 0, "files and memory on the second core");
    printf("Calculating alone: %d ms, while the other core works: %d ms\n",
           (int)(alone / 1000), (int)(together / 1000));

    bdos_call3(0x123, (uint64_t)program, (uint64_t)"/wait", 0);
    bdos_call(0x125, 1);
    do bdos_call2(0x124, 1, (uint64_t)&info);
    while (info.running);
    check(info.code == EXIT_BREAK, "end a program on the second core");
}

// ---- Processes ----

static int code_of(pid_t child)
{
    int status;
    return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int nested(int depth)            // every child creates another one
{
    if (depth == 0) return 0;
    pid_t child = fork();
    if (child < 0) return 100;
    if (child == 0) _exit(nested(depth - 1) + 1);
    return code_of(child);
}

static void test_fork_memory(void)
{
    static int global = 1;
    volatile int local = 1;
    volatile double number = 1.5;
    const size_t large = 10000000;      // more than the program has: comes from the BDOS
    char *block = malloc(large);
    int status;
    CHECK(block != 0);
    if (!block) return;
    memset(block, 'p', large);

    pid_t self = getpid(), child = fork();
    if (child == 0) {
        int ok = getpid() != self && getppid() == self && global == 1 && local == 1
                 && number == 1.5 && block[0] == 'p' && block[large - 1] == 'p';
        global = local = 2;
        number = 3;
        memset(block, 'c', large);
        free(block);
        block = malloc(2 * large);      // and the parent does not lose it
        if (block) memset(block, 'd', 2 * large);
        setenv("FORKTEST", "child", 1);
        _exit(ok && block ? 7 : 8);
    }
    CHECK(child > 0 && getpid() == self);
    CHECK(global == 1 && local == 1 && number == 1.5);
    size_t same = 0;
    while (same < large && block[same] == 'p') same++;
    CHECK(same == large);
    CHECK(getenv("FORKTEST") == 0);
    CHECK(code_of(child) == 7);
    CHECK(waitpid(child, &status, 0) == -1 && errno == ECHILD);
    free(block);

    // The memory of the children is free again
    uint64_t start = bdos_call(0x48, 0x1000);
    bdos_call(0x49, start);
    int good = 0;
    uint64_t began = net_micros();
    for (int i = 0; i < 100; i++) {
        child = fork();
        if (child == 0) {
            bdos_call(0x48, 0x100000);
            _exit(i);
        }
        good += child > 0 && code_of(child) == i;
    }
    CHECK(good == 100);
    printf("fork() takes %d microseconds\n", (int)((net_micros() - began) / 100));
    uint64_t again = bdos_call(0x48, 0x1000);
    bdos_call(0x49, again);
    CHECK(start == again);
    CHECK(nested(5) == 5);
    CHECK(nested(30) == 115);           // the 16th one is refused

    // Two children, and the first one is asked for last
    pid_t first = fork();
    if (first == 0) _exit(1);
    pid_t second = fork();
    if (second == 0) _exit(2);
    CHECK(code_of(second) == 2 && wait(&status) == first && WEXITSTATUS(status) == 1);

    // A crash ends only the child
    printf("Now a crash on purpose:\n");
    fflush(stdout);
    child = fork();
    int *volatile wrong = (int *)8;
    if (child == 0) *wrong = 1;
    CHECK(code_of(child) == 255);
}

static void test_fork_files(void)
{
    static const char name[] = "fork.$$$";
    char dir[300], here[300], text[100];

    // The position is common, closing is not
    int file = open(name, O_CREAT | O_TRUNC | O_RDWR);
    CHECK(file > 2 && write(file, "one ", 4) == 4);
    pid_t child = fork();
    if (child == 0) {
        int ok = write(file, "two ", 4) == 4 && close(file) == 0 && write(file, "x", 1) == -1;
        _exit(ok);
    }
    CHECK(code_of(child) == 1);
    CHECK(write(file, "three", 5) == 5 && lseek(file, 0, SEEK_SET) == 0);
    CHECK(read(file, text, sizeof text) == 13 && memcmp(text, "one two three", 13) == 0);

    // Redirections of the child are over with it, and dup2() keeps a closed file open
    lseek(file, 0, SEEK_SET);
    child = fork();
    if (child == 0) {
        dup2(file, 1);
        close(file);
        _exit(write(1, "1234", 4) != 4 || isatty(1));
    }
    CHECK(code_of(child) == 0);
    CHECK(lseek(file, 0, SEEK_CUR) == 4 && lseek(1, 0, SEEK_CUR) != 4);
    CHECK(close(file) == 0 && remove(name) == 0);

    // The current directory
    getcwd(here, sizeof here);
    CHECK(mkdir("forkdir") == 0);
    child = fork();
    if (child == 0) _exit(chdir("forkdir") != 0);
    CHECK(code_of(child) == 0 && getcwd(dir, sizeof dir) && strcmp(dir, here) == 0);
    chdir("forkdir");
    child = fork();
    if (child == 0) _exit(chdir("..") || rmdir("forkdir"));
    CHECK(code_of(child) == 0 && getcwd(dir, sizeof dir) && strlen(dir) == 3);
    chdir(here);
    CHECK(rmdir("forkdir") == -1);
}

static void test_pipe(const char *program)
{
    char text[100];
    int ends[2];

    // Larger than any buffer
    CHECK(pipe(ends) == 0);
    pid_t child = fork();
    if (child == 0) {
        close(ends[0]);
        for (int i = 0; i < 100000; i++)
            if (write(ends[1], &i, sizeof i) != sizeof i) _exit(1);
        _exit(0);
    }
    close(ends[1]);
    CHECK(code_of(child) == 0);
    int value, count = 0;
    while (read(ends[0], &value, sizeof value) == sizeof value && value == count) count++;
    CHECK(count == 100000);
    struct stat s;
    CHECK(fstat(ends[0], &s) == 0 && S_ISFIFO(s.st_mode));
    CHECK(close(ends[0]) == 0 && read(ends[0], text, 1) == -1);

    // Another program as its source
    CHECK(pipe(ends) == 0);
    child = fork();
    if (child == 0) {
        char *args[] = { (char *)program, "/child", "two words", "", 0 };
        dup2(ends[1], 1);
        close(ends[0]);
        close(ends[1]);
        execv(program, args);
        _exit(99);
    }
    close(ends[1]);
    CHECK(code_of(child) == 42);
    int n = read(ends[0], text, sizeof text);
    CHECK(n == 15 && memcmp(text, "[two words][]\r\n", 15) == 0);
    close(ends[0]);

    CHECK(pipe(ends) == 0);
    close(ends[0]);
    signal(SIGPIPE, SIG_IGN);
    CHECK(write(ends[1], "x", 1) == -1 && errno == EPIPE);
    signal(SIGPIPE, SIG_DFL);
    close(ends[1]);
    int good = 0;
    for (int i = 0; i < 50; i++) {
        good += pipe(ends) == 0;
        close(ends[0]);
        close(ends[1]);
    }
    CHECK(good == 50);

    char *none[] = { "none", 0 };
    CHECK(execv("none.com", none) == -1 && errno == ENOENT);
}

// ---- Handles ----

static void test_dup(void)
{
    static const char name[] = "dup.$$$";
    char text[20];
    int file = open(name, O_CREAT | O_TRUNC | O_RDWR), second = dup(file);
    CHECK(file > 2 && second > 2 && second != file);
    CHECK(write(file, "one ", 4) == 4 && write(second, "two ", 4) == 4);
    CHECK(close(file) == 0 && write(file, "x", 1) == -1 && errno == EBADF);
    CHECK(write(second, "three", 5) == 5);
    CHECK(dup2(second, 50) == 50 && lseek(50, 0, SEEK_SET) == 0);
    CHECK(close(second) == 0 && read(50, text, sizeof text) == 13
          && memcmp(text, "one two three", 13) == 0);
    CHECK(fcntl(50, F_DUPFD, 20) == 20 && fcntl(50, F_DUPFD, 20) == 21 && !isatty(21));
    CHECK(dup2(21, 21) == 21 && dup2(21, 64) == -1 && dup2(33, 34) == -1 && dup(33) == -1);

    // As a shell does it: keep the output, redirect it, and take it back
    fflush(stdout);
    int saved = dup(1);
    CHECK(saved > 2 && dup2(50, 1) == 1);
    printf("!");
    fflush(stdout);
    CHECK(dup2(saved, 1) == 1 && close(saved) == 0);
    CHECK(lseek(50, 0, SEEK_CUR) == 14);

    // A child closes and redirects them, and its parent does not notice
    pid_t child = fork();
    if (child == 0) _exit(close(50) || dup2(1, 21) != 21 || close(20) || isatty(1) != isatty(21));
    CHECK(code_of(child) == 0 && lseek(50, 0, SEEK_CUR) == 14 && lseek(20, 0, SEEK_CUR) == 14
          && lseek(21, 0, SEEK_CUR) == 14);
    CHECK(remove(name) == -1);                  // it is still open
    CHECK(close(50) == 0 && close(20) == 0 && close(21) == 0 && remove(name) == 0);

    // All handles can be used and are free again
    int count = 0, first = open("nul", O_RDONLY), last = first, h;
    while ((h = dup(first)) >= 0) count++, last = h;
    CHECK(errno == EMFILE && last == getdtablesize() - 1 && count == last - first);
    while (last >= first) close(last--);
    CHECK((h = open("nul", O_RDONLY)) == first && close(h) == 0);
}

// ---- Signals and the terminal ----

static volatile int signals = 0;
static sigjmp_buf after_signal;

static void count_signal(int number)
{
    signals = signals * 10 + (number == SIGUSR1 ? 1 : number == SIGCHLD ? 2 : 3);
    if (number == SIGUSR1) raise(SIGUSR2);      // has to wait because of sa_mask
}

static void jump_out(int)
{
    siglongjmp(after_signal, 7);
}

static void test_signals(void)
{
    struct sigaction action = { .sa_handler = count_signal }, old;
    sigset_t set, before;
    sigaddset(&action.sa_mask, SIGUSR2);
    CHECK(sigaction(SIGUSR1, &action, &old) == 0 && old.sa_handler == SIG_DFL);
    CHECK(sigaction(SIGUSR2, &action, 0) == 0 && sigaction(SIGKILL, &action, 0) == -1);
    CHECK(raise(SIGUSR1) == 0 && signals == 13);        // stays, unlike with signal()
    CHECK(kill(getpid(), SIGUSR1) == 0 && signals == 1313);

    signals = 0;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR2);
    CHECK(sigprocmask(SIG_BLOCK, &set, &before) == 0 && raise(SIGUSR2) == 0 && signals == 0);
    CHECK(sigpending(&set) == 0 && sigismember(&set, SIGUSR2));
    CHECK(sigprocmask(SIG_SETMASK, &before, 0) == 0 && signals == 3);

    signals = 0;
    sigaction(SIGCHLD, &action, 0);
    pid_t child = fork();
    if (child == 0) raise(SIGTERM);
    CHECK(signals == 2 && code_of(child) == 128 + SIGTERM);
    CHECK(kill(child, 0) == -1 && errno == ESRCH);
    sigaction(SIGCHLD, &old, 0);

    action.sa_handler = jump_out;
    sigaction(SIGUSR1, &action, 0);
    int r = sigsetjmp(after_signal, 1);
    if (r == 0) raise(SIGUSR1);
    sigprocmask(SIG_BLOCK, 0, &set);
    CHECK(r == 7 && set == before);
    sigaction(SIGUSR1, &old, 0);
    sigaction(SIGUSR2, &old, 0);
    CHECK(strcmp(strsignal(SIGINT), "SIGINT") == 0);
}

static void test_terminal(void)
{
    struct termios before, raw;
    struct winsize size;
    char c;
    if (!isatty(0)) return;
    CHECK(tcgetattr(0, &before) == 0 && before.c_lflag & ICANON && before.c_cc[VMIN] == 1);
    raw = before;
    cfmakeraw(&raw);
    raw.c_cc[VMIN]  = 0;
    raw.c_cc[VTIME] = 2;
    CHECK(tcsetattr(0, TCSAFLUSH, &raw) == 0);
    uint64_t start = net_micros();
    CHECK(read(0, &c, 1) == 0 && net_micros() - start >= 200000);
    CHECK(tcsetattr(0, TCSANOW, &before) == 0);
    CHECK(ioctl(0, TIOCGWINSZ, &size) == 0 && size.ws_row == 30 && size.ws_col == 80);
    int file = open("nul", O_RDONLY);
    CHECK(tcgetattr(file, &raw) == -1 && errno == ENOTTY);
    close(file);
}

static void got_break(int)
{
    printf("[handler]");
}

static void show_key(void)
{
    char c = 0;
    fflush(stdout);
    int n = read(0, &c, 1);
    printf("%d:%d ", n, c);
}

// ctest /keys: these need somebody who types
static int test_keys(void)
{
    struct termios before, t;
    char text[20];
    int n;
    tcgetattr(0, &before);
    t = before;
    t.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(0, TCSANOW, &t);
    printf("Keys: ");
    for (int i = 0; i < 3; i++) show_key();
    t.c_lflag &= ~ISIG;
    tcsetattr(0, TCSANOW, &t);
    printf("\nCtrl-C as a key: ");
    show_key();
    t.c_lflag |= ICANON | ISIG;
    tcsetattr(0, TCSANOW, &t);
    printf("\nPassword: ");
    fflush(stdout);
    n = read(0, text, sizeof text);
    printf("%d characters, %.*s", n, n, text);
    tcsetattr(0, TCSANOW, &before);

    struct sigaction action = { .sa_handler = got_break };
    sigaction(SIGINT, &action, 0);
    printf("Ctrl-C with a handler: ");
    fflush(stdout);
    n = read(0, text, sizeof text);
    printf("%d %d\n", n, errno == EINTR);
    printf("Sleep: ");
    fflush(stdout);
    printf("%d\n", sleep(20) > 0);
    printf("Child: ");
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
        signal(SIGINT, SIG_DFL);
        sleep(20);
        _exit(0);
    }
    printf("%d\n", code_of(child));
    action.sa_handler = SIG_IGN;
    sigaction(SIGINT, &action, 0);
    printf("Ignored: ");
    fflush(stdout);
    n = read(0, text, sizeof text);
    printf("%d\n", n);
    action.sa_handler = SIG_DFL;
    sigaction(SIGINT, &action, 0);
    printf("And now it ends: ");
    fflush(stdout);
    sleep(20);
    printf("ERROR\n");
    return 1;
}

// ---- execvp() ----

static int run_by_name(const char *name, const char *arg)
{
    char *args[] = { (char *)name, "/child", (char *)arg, "b", 0 };
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
        dup2(open("nul", O_WRONLY), 1);
        execvp(name, args);
        _exit(errno == ENOENT ? 99 : 98);
    }
    return code_of(child);
}

// Write a link to another program, see kernel/program.h, and run it. The exit code is that of
// /child, or 45 if the program does not see the name of the link
static int run_link(const char *text)
{
    FILE *f = fopen("linktest.com", "wb");
    if (!f || fputs(text, f) < 0 || fclose(f) != 0) return -1;
    int code = run_by_name("linktest", "link");
    remove("linktest.com");
    return code;
}

static void test_links(const char *program)
{
    char text[400];
    sprintf(text, "#!link %s\r\n", program);
    CHECK(run_link(text) == 46);
    sprintf(text, "#!link  %s", program);
    CHECK(run_link(text) == 46);
    CHECK(run_link("#!link nothing.com\n") == 99);             // no such program
    CHECK(run_link("#!link linktest.com\n") == 98);            // leads to itself
    CHECK(run_link("#!link \n") == 98);

    // Without a directory it is seen from that of the link, not from the current one
    FILE *f = fopen("linktes2.com", "wb");
    CHECK(f && fprintf(f, "#!link %s", program) > 0 && fclose(f) == 0);
    CHECK(run_link("#!link linktes2.com") == 46);
    char here[300], name[310];
    CHECK(getcwd(here, sizeof here) != 0);
    CHECK((f = fopen("linktest.com", "wb")) != 0 && fputs("#!link linktes2.com", f) >= 0
          && fclose(f) == 0);
    sprintf(name, "%s%slinktest.com", here, here[strlen(here) - 1] == '\\' ? "" : "\\");
    CHECK(mkdir("linkdir") == 0 && chdir("linkdir") == 0);
    CHECK(run_by_name(name, "link") == 46);
    chdir(here);
    rmdir("linkdir");
    remove("linktest.com");
    remove("linktes2.com");
}

static void test_exec(const char *program)
{
    char path[300];
    strcpy(path, program);
    *strrchr(path, '.') = 0;
    CHECK(run_by_name("ctest", "a") == 42 && run_by_name("ctest.com", "a") == 42);
    CHECK(run_by_name(path, "a") == 42);
    for (char *s = path; *s; s++) if (*s == '\\') *s = '/';
    CHECK(run_by_name(path, "a") == 42);
    CHECK(run_by_name("nothing", "a") == 99 && run_by_name("ctest", "\"") == 43 &&
          run_by_name("ctest", "\1 \2") == 44);

    FILE *f = fopen("exectest.bat", "w");
    CHECK(f && fprintf(f, "@ctest %%1 %%2 %%3\n") > 0 && fclose(f) == 0);
    CHECK(run_by_name("exectest", "a") == 42);
    remove("exectest.bat");
    pid_t child = fork();
    if (child == 0) execlp("ctest", "ctest", "/variable", NULL);
    CHECK(code_of(child) == 1);
    child = fork();
    if (child == 0) {
        char *args[] = { "ctest", "/variable", 0 }, *env[] = { "FORKTEST=x", 0 };
        execve(program, args, env);
    }
    CHECK(code_of(child) == 0);
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "/keys") == 0) return test_keys();
    if (argc == 2 && strcmp(argv[1], "/variable") == 0) return getenv("FORKTEST") == 0;
    if (argc == 4 && strcmp(argv[1], "/child") == 0) {      // see test_pipe()
        printf("[%s][%s]\n", argv[2], argv[3]);
        if (strcmp(argv[2], "link") == 0)                   // see run_link()
            return strstr(argv[0], "LINKTEST.COM") || strstr(argv[0], "linktest.com") ? 46 : 45;
        return strcmp(argv[2], "\"") == 0 ? 43 : strcmp(argv[2], "\1 \2") == 0 ? 44 : 42;
    }
    if (argc > 1 && strcmp(argv[1], "/core") == 0) {        // see test_cores()
        int errors = 0;
        for (int i = 0; i < 3; i++) {
            calculate();
            errors += work(2);
        }
        printf("%d errors on the second core\n", errors);
        return errors != 0;
    }
    if (argc > 1 && strcmp(argv[1], "/wait") == 0)
        for (;;) bdos_call(0x0B, 0);
    if (argc > 1 && stricmp(argv[1], "/i") == 0) {  // read input
        char line[100];
        printf("What is your name? ");
        if (fgets(line, sizeof line, stdin)) printf("Hello %s", line);
        return 0;
    }
    for (int i = 0; i < argc; i++) printf("argv[%d] = [%s]\n", i, argv[i]);
    const char *path = getenv("path");
    printf("PATH = %s\n", path ? path : "(not set)");

    atexit(goodbye);
    test_pointers();
    test_format();
    test_float();
    test_strings();
    test_memory();
    test_sort();
    test_jump();
    test_files();
    test_more();
    test_time();
    test_languages();
    fflush(stdout);
    test_fork_memory();
    test_fork_files();
    test_pipe(argv[0]);
    test_dup();
    test_signals();
    test_terminal();
    test_exec(argv[0]);
    test_links(argv[0]);
    test_cores(argv[0]);
    printf("%d checks, %d errors\n", tests, failures);
    return failures != 0;
}
