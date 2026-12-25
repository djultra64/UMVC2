/* The same 854 x 480 coordinate system drives the setup display and its pointer targets.
   This page must work before there is a game disc or even a writable data directory. */
#ifndef SETUP_VIEW_H
#define SETUP_VIEW_H

#include <stdint.h>
#include "port_actions.h"

enum { PAGE_DISC1, PAGE_DISC2, PAGE_BROWSE, PAGE_COPY, PAGE_DONE };
enum { ROW_FOUND, ROW_BROWSE, ROW_DIALOG, ROW_QUIT, ROW_KEEP, ROW_PLACE, ROW_UP, ROW_DIR, ROW_FILE, ROW_USE };

typedef struct {
    int kind, off;
    char text[272], path[1100];
    long long bytes;
} SetupRow;

typedef struct {
    int page, game, ready[2];
    const SetupRow* rows;
    int count, selected, top;
    const char *directory, *path, *status, *file;
    uint32_t status_color, used, total;     /* KiB copied, KiB total */
    int files;
    ActionHint hints[MAX_ACTION_HINTS];
} SetupView;

void setup_draw(uint32_t* canvas, const SetupView* view, uint32_t ms);
void setup_draw_hints(uint32_t* canvas, int center, int y, const ActionHint hints[MAX_ACTION_HINTS]);
int setup_visible(int page);
int setup_hit(int page, int top, int count, int selected, float x, float y);
#endif
