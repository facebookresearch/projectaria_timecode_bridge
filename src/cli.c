/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    cli.c
 * @brief   Simple non-blocking UART console for runtime configuration.
 */

#include "cli.h"
#include "channels.h"
#include "console_rx.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Both console I/O functions come from syscalls_meta.c: __io_putchar as
 * `int(int)` and __io_getcharNonBlocking as `uint8_t(uint8_t*)`. The sample's
 * SDK_EVAL_Com.h declares a different signature for __io_putchar
 * (void(char)) — including that header here causes a conflict — so we
 * skip it and forward-declare locally. */
extern uint8_t __io_getcharNonBlocking(uint8_t *data);
extern int     __io_putchar(int ch);

#define CLI_LINE_MAX 64

static char     line[CLI_LINE_MAX];
static uint16_t line_len = 0;

static const char *PROMPT = "> ";

static void cli_prompt(void)
{
    printf("%s", PROMPT);
}

/* ---- small parsing helpers ---- */

static char to_lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

/* Case-insensitive equality of a NUL-terminated token against a literal. */
static int tok_ieq(const char *tok, const char *lit)
{
    while (*tok && *lit) {
        if (to_lower(*tok) != to_lower(*lit)) {
            return 0;
        }
        tok++;
        lit++;
    }
    return (*tok == '\0' && *lit == '\0');
}

/* Parse an unsigned decimal in [0,255]. Returns 0 on success, -1 on error. */
static int parse_u8(const char *s, uint8_t *out)
{
    if (s == NULL || *s == '\0') {
        return -1;
    }
    uint32_t v = 0;
    for (const char *p = s; *p; ++p) {
        if (*p < '0' || *p > '9') {
            return -1;
        }
        v = v * 10u + (uint32_t)(*p - '0');
        if (v > 255u) {
            return -1;
        }
    }
    *out = (uint8_t)v;
    return 0;
}

/* Parse a signed decimal int32. Returns 0 on success, -1 on error. */
static int parse_i32(const char *s, int32_t *out)
{
    if (s == NULL || *s == '\0') {
        return -1;
    }
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    else if (*s == '+') {
        s++;
    }
    if (*s == '\0') {
        return -1;
    }
    int64_t v = 0;
    for (const char *p = s; *p; ++p) {
        if (*p < '0' || *p > '9') {
            return -1;
        }
        v = v * 10 + (*p - '0');
        if (v > 2147483648LL) { /* out of int32 range */
            return -1;
        }
    }
    if (!neg && v > 2147483647LL) {
        return -1;
    }
    *out = (int32_t)(neg ? -v : v);
    return 0;
}

/* Parse an unsigned decimal in [0, UINT32_MAX]. Returns 0 on success, -1 on error. */
static int parse_u32(const char *s, uint32_t *out)
{
    if (s == NULL || *s == '\0') {
        return -1;
    }
    uint64_t v = 0;
    for (const char *p = s; *p; ++p) {
        if (*p < '0' || *p > '9') {
            return -1;
        }
        v = v * 10u + (uint32_t)(*p - '0');
        if (v > 4294967295ULL) {
            return -1;
        }
    }
    *out = (uint32_t)v;
    return 0;
}

/* Big-endian pack of 4-octet broadcaster address into uint32 (b[0] = MSB).
 * Matches the firmware-side convention used by xavier_oatmeal_shell.py. */
static uint32_t badd_to_u32(const uint8_t b[4])
{
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

/* Parse either "a.b.c.d" (4 dot-separated octets) or decimal uint32
 * (big-endian unpacked into 4 bytes). Returns 0 on success, -1 on error. */
static int parse_badd(char *s, uint8_t out[4])
{
    if (s == NULL || *s == '\0') {
        return -1;
    }
    if (strchr(s, '.') == NULL) {
        uint32_t id;
        if (parse_u32(s, &id) != 0) {
            return -1;
        }
        out[0] = (uint8_t)(id >> 24);
        out[1] = (uint8_t)(id >> 16);
        out[2] = (uint8_t)(id >> 8);
        out[3] = (uint8_t)id;
        return 0;
    }
    for (int i = 0; i < 4; ++i) {
        char *dot = strchr(s, '.');
        if (i < 3) {
            if (dot == NULL) {
                return -1;
            }
            *dot = '\0';
        }
        else {
            if (dot != NULL) {
                return -1; /* too many octets */
            }
        }
        if (parse_u8(s, &out[i]) != 0) {
            return -1;
        }
        if (i < 3) {
            s = dot + 1;
        }
    }
    return 0;
}

/* ---- printing helpers ---- */

static void print_channel(void)
{
    uint8_t  ch   = app_get_channel();
    uint32_t freq = channel_to_freq_hz(ch);
    printf("channel : %u   (%lu kHz)\r\n", (unsigned)ch, (unsigned long)(freq / 1000u));
}

static void print_badd(void)
{
    uint8_t b[4];
    app_get_badd(b);
    printf(
        "bcast id: %u.%u.%u.%u  (%lu)\r\n", b[0], b[1], b[2], b[3], (unsigned long)badd_to_u32(b));
}

static void print_debug(void)
{
    printf("debug   : %s\r\n", app_get_debug() ? "on" : "off");
}

static void print_sniffer(void)
{
    printf("sniffer : %s\r\n", app_get_sniffer() ? "on" : "off");
}

static void print_leds(void)
{
    printf("tx led  : %s\r\n", app_get_tx_led() ? "on" : "off");
    printf("ltc led : %s\r\n", app_get_ltc_led() ? "on" : "off");
}

static void print_air_delay(void)
{
    printf("air delay: %ld us\r\n", (long)app_get_air_delay_us());
}

static void print_help(void)
{
    printf("commands:\r\n");
    printf("  help                 show this help\r\n");
    printf("  show                 show current settings\r\n");
    printf("  chan                 show current channel + frequency\r\n");
    printf("  chan <n>             set channel (0-2, 10-40)\r\n");
    printf("  bid                  show broadcaster id\r\n");
    printf("  bid <a.b.c.d>        set broadcaster id (IPv4-style)\r\n");
    printf("  bid <N>              set broadcaster id (uint32 decimal)\r\n");
    printf("  debug <on|off>       toggle per-packet TX printout\r\n");
    printf("  sniff                show sniffer (RX) mode state\r\n");
    printf("  sniff <on|off>       listen on channel, dump received packets\r\n");
    printf("  led                  show LED enable states\r\n");
    printf("  led tx <on|off>      enable/disable TX (green) LED\r\n");
    printf("  led ltc <on|off>     enable/disable LTC (blue) LED\r\n");
    printf("  air_delay            show LTC->air propagation delay (us)\r\n");
    printf("  air_delay <us>       set LTC->air propagation delay (signed us)\r\n");
}

static void print_show(void)
{
    print_channel();
    print_badd();
    print_debug();
    print_sniffer();
    print_leds();
    print_air_delay();
}

/* ---- command handlers ---- */

/* Trailer for "setting changed" confirmations, reflecting whether the change
 * actually reached the EEPROM (app_set_* return 1 on persist, 0 on write
 * failure — the change still takes effect in RAM for this session). */
static const char *saved_suffix(int saved)
{
    return saved ? ", saved" : ", EEPROM save failed (not persisted)";
}

static void cmd_chan(char *arg)
{
    if (arg == NULL) {
        print_channel();
        return;
    }
    uint8_t ch;
    if (parse_u8(arg, &ch) != 0) {
        printf("error: bad channel number\r\n");
        return;
    }
    enum app_config_status status = app_set_channel(ch);
    if (status == APP_CONFIG_INVALID) {
        printf("error: channel %u invalid (allowed: 0-2, 10-40)\r\n", (unsigned)ch);
        return;
    }
    printf(
        "channel %u (%lu kHz) queued for idle retune\r\n",
        (unsigned)ch,
        (unsigned long)(channel_to_freq_hz(ch) / 1000u));
}

static void cmd_bid(char *arg)
{
    if (arg == NULL) {
        print_badd();
        return;
    }
    uint8_t b[4];
    if (parse_badd(arg, b) != 0) {
        printf("error: bad broadcaster id (use 'a.b.c.d' or decimal uint32 0..4294967295)\r\n");
        return;
    }
    int saved = app_set_badd(b);
    printf(
        "bcast id set to %u.%u.%u.%u (%lu)%s\r\n",
        b[0],
        b[1],
        b[2],
        b[3],
        (unsigned long)badd_to_u32(b),
        saved_suffix(saved));
}

static void cmd_debug(char *arg)
{
    if (arg == NULL) {
        print_debug();
        return;
    }
    if (tok_ieq(arg, "on")) {
        app_set_debug(1);
        printf("debug on\r\n");
    }
    else if (tok_ieq(arg, "off")) {
        app_set_debug(0);
        printf("debug off\r\n");
    }
    else {
        printf("error: use 'debug on' or 'debug off'\r\n");
    }
}

static void cmd_sniff(char *arg)
{
    if (arg == NULL) {
        print_sniffer();
        return;
    }
    if (tok_ieq(arg, "on")) {
        app_set_sniffer(1);
        if (!channel_is_valid(app_get_channel())) {
            /* The main loop keeps the radio parked until a channel is set, so RX
             * is not armed yet; it starts once a channel is configured. */
            printf("sniffer on, but channel not set; rx not enabled\r\n");
        }
        else {
            printf("sniffer on\r\n");
        }
    }
    else if (tok_ieq(arg, "off")) {
        app_set_sniffer(0);
        printf("sniffer off\r\n");
    }
    else {
        printf("error: use 'sniff on' or 'sniff off'\r\n");
    }
}

static void cmd_led(char *arg)
{
    if (arg == NULL) {
        print_leds();
        return;
    }

    /* split arg into '<which> <state>' */
    char *which = arg;
    char *state = strchr(arg, ' ');
    if (state != NULL) {
        *state = '\0';
        state++;
        while (*state == ' ') {
            state++;
        }
        if (*state == '\0') {
            state = NULL;
        }
    }
    if (state == NULL) {
        printf("error: use 'led tx on|off' or 'led ltc on|off'\r\n");
        return;
    }

    int on;
    if (tok_ieq(state, "on")) {
        on = 1;
    }
    else if (tok_ieq(state, "off")) {
        on = 0;
    }
    else {
        printf("error: state must be 'on' or 'off'\r\n");
        return;
    }

    if (tok_ieq(which, "tx")) {
        int saved = app_set_tx_led(on);
        printf("tx led %s%s\r\n", on ? "on" : "off", saved_suffix(saved));
    }
    else if (tok_ieq(which, "ltc")) {
        int saved = app_set_ltc_led(on);
        printf("ltc led %s%s\r\n", on ? "on" : "off", saved_suffix(saved));
    }
    else {
        printf("error: use 'led tx ...' or 'led ltc ...'\r\n");
    }
}

static void cmd_air_delay(char *arg)
{
    if (arg == NULL) {
        print_air_delay();
        return;
    }
    int32_t us;
    if (parse_i32(arg, &us) != 0) {
        printf("error: bad air delay (signed integer microseconds)\r\n");
        return;
    }
    int saved = app_set_air_delay_us(us);
    printf("air delay set to %ld us%s\r\n", (long)us, saved_suffix(saved));
}

/* Split the line into command + (optional) single argument and dispatch. */
static void process_line(char *s)
{
    /* skip leading spaces */
    while (*s == ' ') {
        s++;
    }
    if (*s == '\0') {
        return; /* empty line */
    }

    char *cmd = s;
    char *arg = strchr(s, ' ');
    if (arg != NULL) {
        *arg = '\0';
        arg++;
        while (*arg == ' ') {
            arg++;
        }
        if (*arg == '\0') {
            arg = NULL;
        }
    }

    if (tok_ieq(cmd, "help") || tok_ieq(cmd, "?")) {
        print_help();
    }
    else if (tok_ieq(cmd, "show") || tok_ieq(cmd, "status")) {
        print_show();
    }
    else if (tok_ieq(cmd, "chan")) {
        cmd_chan(arg);
    }
    else if (tok_ieq(cmd, "bid")) {
        cmd_bid(arg);
    }
    else if (tok_ieq(cmd, "debug")) {
        cmd_debug(arg);
    }
    else if (tok_ieq(cmd, "sniff")) {
        cmd_sniff(arg);
    }
    else if (tok_ieq(cmd, "led")) {
        cmd_led(arg);
    }
    else if (tok_ieq(cmd, "air_delay")) {
        cmd_air_delay(arg);
    }
    else {
        printf("unknown command: '%s' (try 'help')\r\n", cmd);
    }
}

/* ---- public API ---- */

void cli_init(void)
{
    /* Unbuffered stdout so printf output stays ordered with the char-at-a-time
     * echo (__io_putchar); otherwise a newline-less prompt sits in the stdio
     * buffer and flushes after the next echoed command. */
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("\r\n");
    printf("==============================================\r\n");
    printf(" timecode_bridge console  v1.0\r\n");
    printf("==============================================\r\n");
    print_show();
    printf("----------------------------------------------\r\n");
    printf(" type 'help' for commands\r\n");
    cli_prompt();
}

void cli_poll(void)
{
    static unsigned char last_eol            = 0;
    static int           rx_restart_reported = 0;
    unsigned char        c;

    if (console_rx_recover()) {
        /* Bytes received before the error may be partial or corrupted. */
        line_len = 0;
        last_eol = 0;
        /* Report only the first restart: the console output is blocking. */
        if (!rx_restart_reported) {
            rx_restart_reported = 1;
            printf("\r\nconsole: input restarted after a UART receive error\r\n");
            cli_prompt();
        }
    }
    while (__io_getcharNonBlocking(&c)) {
        if (c == '\r' || c == '\n') {
            /* Collapse a CR/LF (or LF/CR) pair into a single line submit. */
            if (last_eol != 0 && c != last_eol) {
                last_eol = 0;
                continue;
            }
            last_eol = c;
            printf("\r\n");
            line[line_len] = '\0';
            process_line(line);
            line_len = 0;
            cli_prompt();
        }
        else if (c == 0x08 || c == 0x7f) { /* backspace / DEL */
            last_eol = 0;
            if (line_len > 0) {
                line_len--;
                printf("\b \b"); /* erase last char on terminal */
            }
        }
        else if (c >= 0x20 && c < 0x7f) { /* printable */
            last_eol = 0;
            if (line_len < CLI_LINE_MAX - 1) {
                line[line_len++] = (char)c;
                __io_putchar((char)c); /* echo */
            }
        }
        /* other control chars ignored */
    }
}
