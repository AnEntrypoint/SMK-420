/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "picture.h"

static uint32_t bad;
#define CHECK(x) do { if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static uint16_t wire(uint32_t colour) { return (uint16_t)(colour >> 8 | colour << 8); }

static void pixels_are_written(const char *where, const char *name, const char *file_name)
{
    static const struct { uint16_t colour; uint8_t red, green, blue; } TOLD[] = {
        {0xF800, 255, 0, 0}, {0x07E0, 0, 255, 0}, {0x001F, 0, 0, 255}, {0xFFFF, 255, 255, 255}, {0x0821, 8, 4, 8}, {0x8410, 131, 129, 131}, {0x0000, 0, 0, 0},
    };
    static uint8_t got[15 + 240 * 240 * 3 + 16];
    char path[600];
    for (uint32_t i = 0; i < 240u * 240u; i++) dots[i] = wire(TOLD[i % 7u].colour);
    folder = where;
    picture(name);
    snprintf(path, sizeof path, "%s/%s", where, file_name);
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    if (!f) return;
    size_t size = fread(got, 1, sizeof got, f);
    fclose(f);
    remove(path);
    CHECK(size == 15u + 240u * 240u * 3u);
    CHECK(!memcmp(got, "P6 240 240 255\n", 15));
    for (uint32_t i = 0; i < 240u * 240u; i += 1u + (i < 14u ? 0u : 997u)) {
        CHECK(got[15u + i * 3u] == TOLD[i % 7u].red);
        CHECK(got[15u + i * 3u + 1u] == TOLD[i % 7u].green);
        CHECK(got[15u + i * 3u + 2u] == TOLD[i % 7u].blue);
    }
}

int main(int argc, char **argv)
{
    const char *where = argc > 1 ? argv[1] : "/tmp";
    pixels_are_written(where, "first", "01-first.ppm");
    pixels_are_written(where, "next", "02-next.ppm");
    pid_t child = fork();
    if (!child) {
        folder = "/nonexistent-audit-folder/below";
        picture("lost");
        _exit(0);
    }
    int status = 0;
    CHECK(child > 0 && waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 1);
    return bad != 0;
}
