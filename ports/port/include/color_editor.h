#ifndef COLOR_EDITOR_H
#define COLOR_EDITOR_H

#include <stdint.h>
#include "port_actions.h"

enum ColorScreen { COLOR_CLOSED, COLOR_ROSTER, COLOR_LIST, COLOR_EDIT, COLOR_RGB, COLOR_TRANSFER,
                   COLOR_COMPARE, COLOR_SWITCH, COLOR_LEAVE };
enum ColorRow { ROW_COLOR, ROW_BANK, ROW_FIRST, ROW_MIDDLE, ROW_LAST, ROW_TOOLS, ROW_COUNT };
enum ColorTool { TOOL_COPY, TOOL_PASTE, TOOL_UNDO, TOOL_RESTORE, TOOL_COMPARE, TOOL_SAVE, TOOL_COUNT };
enum ColorLeave { LEAVE_KEEP, LEAVE_SAVE, LEAVE_DISCARD, LEAVE_COUNT };
enum { COLOR_ENTRIES = 32, COLOR_HISTORY = 32 };

typedef struct {
    uint16_t colors[COLOR_ENTRIES];
    int bank, swatch;
} ColorSnapshot;

/* Presentation only. A draft, its last successful save and its undo history
   always belong to one (fighter, resolved color) pair. */
typedef struct {
    enum ColorScreen screen;
    const signed char (*grid)[8];
    const signed char *counts;
    uint32_t owned[2];
    int x, y, fighter, index, banks;
    int row, bank, swatch, channel, tool;
    int target, answer, comparing, copied;
    uint16_t clipboard, before;
    uint16_t draft[COLOR_ENTRIES], saved[COLOR_ENTRIES], factory[COLOR_ENTRIES];
    ColorSnapshot history[COLOR_HISTORY];
    int depth;
    const char *notice;
    int timeout, repeat;
    unsigned held, previous[2];
} ColorEditor;

void editor_open(ColorEditor *e, const signed char grid[8][8], const signed char *counts,
                 uint32_t low, uint32_t high);
int editor_action(int index);
int editor_unlocked(const ColorEditor *e, int index);
int editor_dirty(const ColorEditor *e);
int editor_offset(const ColorEditor *e);
int editor_players(ColorEditor *e, unsigned p1, unsigned p2, int last, int *player);
int editor_step(ColorEditor *e, unsigned keys);  /* native menu sound, 0 for silence */

#endif
