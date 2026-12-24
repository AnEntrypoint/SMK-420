#include <stdio.h>
#include <string.h>
#include "screen.h"

enum { SIDE = 240, LINE = 24, LINES = 4 };
static uint16_t glass[SIDE * SIDE];

static int drawn(const char *path, const char *const text[LINES])
{
    static const uint32_t ROW[LINES] = {60, 90, 140, 170};
    memset(glass, 0, sizeof glass);
    for (uint32_t n = 0; n < LINES; n++) {
        scr_canvas_t to = {glass + ROW[n] * SIDE, 0, 0, SIDE, LINE};
        scr_fill(&to, 0, 0, SIDE, LINE, SCR_GROUND);
        scr_write_text(&to, SIDE, text[n], SCR_FACE_TEXT, 1, LINE / 2, SCR_INK);
    }
    FILE *file = fopen(path, "wb");
    return file && fwrite(glass, 1, sizeof glass, file) == sizeof glass && !fclose(file);
}

int main(int count, char **words)
{
    static const char *const RIGHT[LINES] = {"TWO STARTS FAILED", "USB DOWNLOAD MODE", "RESTORE OR UPDATE", "FROM THE COMPUTER"};
    static const char *const WRONG[LINES] = {"TWO STARTS FAILED", "USB DOWNLOAD MODE", "RESTORE OF UPDATE", "FROM THE COMPUTER"};
    return count == 3 && drawn(words[1], RIGHT) && drawn(words[2], WRONG) ? 0 : 1;
}
