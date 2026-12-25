/* The first page must stand alone on an empty install. Exercise the exact logical
   canvas used by the menu, including the hit areas shared by touch and mouse. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "rd.h"
#include "setup_view.h"

static uint32_t frame[RD_WIDTH * RD_HEIGHT];
static uint32_t previous[RD_WIDTH * RD_HEIGHT];

static int changed(int x, int y, int w, int h) {
    int count = 0;
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
            count += frame[j * RD_WIDTH + i] != previous[j * RD_WIDTH + i];
    return count;
}

int main(void) {
    SetupRow choices[] = {
        { .kind = ROW_BROWSE, .text = "BROWSE FILES" },
        { .kind = ROW_DIALOG, .text = "SYSTEM FILE PICKER" },
        { .kind = ROW_QUIT, .text = "QUIT" }
    };
    SetupView v = { .page = PAGE_DISC1, .rows = choices, .count = 3, .hints = {
        { HINT_KEY, "ENTER", "SELECT" }, { HINT_KEY, "ESC", "QUIT" }, { HINT_KEY, "TAB", "DIALOG" }
    }};
    setup_draw(frame, &v, 0);
    for (int i = 0; i < RD_WIDTH * RD_HEIGHT; ++i) assert((frame[i] >> 24) == 255);
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 120, 240) == -1);  /* artwork */
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 515, 240) == 0);
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 515, 285) == 1);
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 515, 330) == 2);
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 515, 405) == -1);
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 352, 239) == 0); /* expanded focus */
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 352, 285) == -1);
    assert(setup_hit(PAGE_DISC1, 0, 3, 0, 352, 222) == -1); /* curved corner */
    assert(setup_hit(PAGE_DISC1, 0, 3, 1, 352, 285) == 1);
    assert(setup_hit(PAGE_DISC1, 0, 3, 1, 352, 239) == -1);
    memcpy(previous, frame, sizeof frame);
    v.selected = 1;
    setup_draw(frame, &v, 0);
    assert(changed(395, 224, 250, 30) > 1500 && changed(395, 270, 250, 30) > 1500);
    assert(!changed(0, 0, RD_WIDTH, 120));
    v.selected = 0;
    v.hints[0] = (ActionHint){ HINT_CROSS, "CROSS", "SELECT" };
    setup_draw(frame, &v, 0);
    assert(changed(0, 415, RD_WIDTH, 65) > 50 && !changed(0, 0, RD_WIDTH, 385));
    v.page = PAGE_DISC2;
    v.game = 1;
    v.ready[0] = 1;
    setup_draw(frame, &v, 0);
    assert(changed(0, 0, RD_WIDTH, 120) > 250 && changed(80, 130, 670, 90) > 900);

    SetupRow files[16] = {0};
    for (int i = 0; i < 16; ++i) {
        files[i].kind = i % 2 ? ROW_DIR : ROW_FILE;
        memset(files[i].text, 'A' + i, sizeof files[i].text - 1);
    }
    v.page = PAGE_BROWSE;
    v.rows = files;
    v.count = 16;
    v.selected = v.top = 5;
    v.directory = "/directory with spaces/México/日本語";
    setup_draw(frame, &v, 17);
    assert(setup_hit(PAGE_BROWSE, 5, 16, 5, 427, 170) == 5);
    assert(setup_hit(PAGE_BROWSE, 5, 16, 5, 427, 200) == 6);
    assert(setup_hit(PAGE_BROWSE, 5, 16, 5, 427, 96) == -1);
    assert(setup_hit(PAGE_BROWSE, 5, 16, 5, -1, 168) == -1);
    for (int i = 0; i < setup_visible(PAGE_BROWSE); ++i)
        assert(setup_hit(PAGE_BROWSE, 5, 16, 5, 427, 170 + 30 * i) == 5 + i);

    v.status = "This looks like Capcom vs. SNK 2 but not that release. Choose the complete Japanese disc.";
    v.status_color = 0xffff8888;
    memcpy(previous, frame, sizeof frame);
    setup_draw(frame, &v, 17);
    assert(changed(30, 380, 790, 45) > 100);
    v.status = NULL;
    v.page = PAGE_COPY;
    v.file = "PL25_TBL.BIN";
    v.path = files[0].text;
    assert(setup_hit(PAGE_COPY, 0, 3, 0, 515, 240) == -1);
    setup_draw(frame, &v, 16);                         /* total unknown */
    v.total = 1024 * 1024;
    v.used = 1;
    setup_draw(frame, &v, 16);
    memcpy(previous, frame, sizeof frame);
    v.status = "Checking the disc...";
    setup_draw(frame, &v, 16);
    assert(!changed(0, 385, RD_WIDTH, 40));
    v.status = NULL;
    memcpy(previous, frame, sizeof frame);
    v.used = v.total;
    setup_draw(frame, &v, 16);
    assert(changed(315, 210, 408, 108) > 800);
    v.page = PAGE_DONE;
    v.ready[1] = 1;
    setup_draw(frame, &v, 0);
    assert(setup_hit(PAGE_DONE, 0, 0, 0, 515, 330) == 0);
    assert(setup_hit(PAGE_DONE, 0, 0, 0, 105, 300) == -1);
    puts("Disc Setup pages, status, device prompts and hit areas passed");
}
