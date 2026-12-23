/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);
void __sanitizer_set_death_callback(void (*call)(void));

static uint8_t input[1500];
static size_t length;
static const char *found;
static int replays;

static void keep(void)
{
    if (replays) return;
    int file = open(found, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (file < 0) return;
    if (write(file, input, length) < 0) replays = 1;
    close(file);
}
static void stopped(int sig) { keep(); _exit(sig == SIGALRM ? 70 : 77); }

static uint64_t state = 0x9E3779B97F4A7C15u;
static uint32_t dice(void) { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return (uint32_t)(state >> 32); }

int main(int count, char **word)
{
    if (count < 3) return 2;
    int seconds = atoi(word[1]);
    found = word[2];
    signal(SIGABRT, stopped);
    signal(SIGALRM, stopped);
    __sanitizer_set_death_callback(keep);
    if (!seconds) {
        replays = 1;
        FILE *file = fopen(found, "rb");
        if (!file) return 2;
        length = fread(input, 1, sizeof input, file);
        fclose(file);
        alarm(20);
        uint8_t *exact = malloc(length ? length : 1);
        memcpy(exact, input, length);
        LLVMFuzzerTestOneInput(exact, length);
        free(exact);
        return 0;
    }
    time_t end = time(0) + seconds;
    uint32_t runs = 0;
    for (; time(0) < end; runs++) {
        uint32_t kind = dice() % 4u, plain = dice() & 255u;
        length = kind ? 4u + dice() % 200u : 4u + dice() % (sizeof input - 4u);
        for (size_t i = 0; i < length; i++) input[i] = kind == 3u && dice() % 4u ? (uint8_t)plain : (uint8_t)dice();
        alarm(20);
        uint8_t *exact = malloc(length);
        memcpy(exact, input, length);
        LLVMFuzzerTestOneInput(exact, length);
        free(exact);
    }
    printf("random inputs: %u\n", runs);
    return 0;
}
