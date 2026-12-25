/* Real key transitions, palette storage and atomic writes. Only the disc is synthetic. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "color_editor.h"
#include "color_store.h"
#include "color_preview.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%d: %s\n", __LINE__, #x); exit(1); } } while (0)
#define BUTTON(action) (1u << (action))

static const signed char counts[60] = { [0] = 2, [52] = 1 };
static const signed char grid[8][8] = { [2] = { -1, -1, 0, 52, -1, -1, -1, -1 } };
static uint16_t factory[6][128];
static int fighter;
static ColorEditor state;

int color_preview_load(int id, const signed char *banks) {
    fighter = id;
    return banks == counts && (id == 0 || id == 52);
}
int color_preview_banks(void) { return counts[fighter]; }
const uint16_t *color_preview_factory(int index) {
    CHECK((unsigned)index < 6);
    return factory[index];
}

static void press(int key) {
    editor_step(&state, BUTTON(key));
    editor_step(&state, 0);
}

static void begin(unsigned mask) {
    editor_open(&state, grid, counts, mask, 1u << 20);
    editor_step(&state, 0);
    CHECK(state.screen == COLOR_ROSTER && state.fighter == 0);
}

static void choose(int index) {
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_LIST);
    for (int i = 0; i < index; ++i) press(ACT_DOWN);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_EDIT && state.index == index);
}

static void access_and_release(void) {
    const int expected[] = {0, 2, 4, 1, 3, 5};
    for (int i = 0; i < 6; ++i) {
        begin(1);
        press(ACT_B1 + i);  /* Attacks by themselves never bypass the list. */
        CHECK(state.screen == COLOR_ROSTER);
        choose(expected[i]);
        CHECK(editor_action(state.index) == ACT_B1 + i);
        CHECK(state.draft[1] == 0xF1A0 + expected[i]);
        CHECK(!editor_dirty(&state));
    }
    begin(0);
    unsigned south = BUTTON(ACT_B4) | BUTTON(ACT_CONFIRM) | BUTTON(ACT_APPLY);
    unsigned east = BUTTON(ACT_B5) | BUTTON(ACT_BACK) | BUTTON(ACT_EDITOR_BACK);
    for (int frame = 0; frame < 32; ++frame) editor_step(&state, south);
    CHECK(state.screen == COLOR_LIST && state.index == 0);
    press(ACT_UP);
    press(ACT_START);
    CHECK(state.screen == COLOR_LIST && state.index == 5 && state.notice);
    press(ACT_UP);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_LIST && state.index == 4 && state.notice);
    editor_step(&state, east);
    editor_step(&state, 0);
    CHECK(state.screen == COLOR_ROSTER);
    press(ACT_RIGHT);
    CHECK(state.fighter == 52 && state.index == 0);
    press(ACT_START);
    press(ACT_UP);
    press(ACT_START);
    CHECK(state.screen == COLOR_EDIT && state.index == 5 && state.banks == 1);
    editor_step(&state, BUTTON(ACT_START) | BUTTON(ACT_SAVE));
    CHECK(state.screen == COLOR_RGB);
    editor_step(&state, 0);
    press(ACT_START);
    press(ACT_UP);
    CHECK(state.row == ROW_COLOR);
    press(ACT_BACK);
    CHECK(state.screen == COLOR_LIST && state.index == 5);
    press(ACT_BACK);
    CHECK(state.screen == COLOR_ROSTER && state.fighter == 52);
    editor_step(&state, east);
    CHECK(state.screen == COLOR_CLOSED);
}

static void adjust(void) {
    press(ACT_APPLY);
    CHECK(state.screen == COLOR_RGB);
    press(ACT_RIGHT);
    press(ACT_APPLY);
    CHECK(state.screen == COLOR_EDIT && editor_dirty(&state));
}

static void rgb_and_banks(void) {
    begin(0);
    choose(0);
    CHECK(editor_offset(&state) == 1);
    press(ACT_APPLY);
    press(ACT_RIGHT);
    CHECK(state.draft[1] == 0xF2A0);
    press(ACT_UP);   /* All channels */
    press(ACT_LEFT);
    CHECK(state.draft[1] == 0xF190);
    press(ACT_EDITOR_BACK);
    CHECK(state.draft[1] == 0xF1A0 && !editor_dirty(&state) && !state.depth);
    adjust();
    editor_step(&state, BUTTON(ACT_COMPARE));
    CHECK(state.comparing && state.draft[1] == 0xF2A0);
    editor_step(&state, 0);
    CHECK(!state.comparing);
    press(ACT_UNDO);
    CHECK(!editor_dirty(&state));
    press(ACT_RIGHT);    /* transparent entry */
    press(ACT_APPLY);
    CHECK(state.screen == COLOR_EDIT && !state.depth && state.swatch == 2);
    press(ACT_LEFT);
    press(ACT_RULES);    /* open tools directly on the current swatch */
    CHECK(state.row == ROW_TOOLS);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_TRANSFER);
    press(ACT_CONFIRM);   /* copy */
    CHECK(state.copied && state.row == ROW_FIRST);
    press(ACT_UP);
    CHECK(state.row == ROW_BANK);
    press(ACT_RIGHT);
    CHECK(state.bank == 1);
    press(ACT_DOWN);
    press(ACT_RULES);
    CHECK(state.row == ROW_TOOLS);
    press(ACT_RIGHT);
    press(ACT_CONFIRM);
    press(ACT_APPLY);  /* paste across banks, preserve destination alpha */
    CHECK(state.draft[17] == 0x81A0 && editor_dirty(&state));
    CHECK(state.draft[0] == 0xFE00 && state.draft[16] == 0xFF00);
    press(ACT_UNDO);
    CHECK(!editor_dirty(&state) && state.draft[17] == 0x8FFF);
}

static void cursor_tools(void) {
    begin(0);
    choose(0);
    for (int i = 0; i < 3; ++i) press(ACT_DOWN);
    CHECK(state.row == ROW_TOOLS && state.tool == TOOL_COPY);
    press(ACT_CONFIRM);
    press(ACT_BACK);
    CHECK(!state.copied && state.row == ROW_LAST && state.screen == COLOR_EDIT);
    press(ACT_DOWN);
    press(ACT_CONFIRM);
    press(ACT_UP);
    press(ACT_UP);
    press(ACT_CONFIRM);
    CHECK(state.copied && state.clipboard == 0x1A0);

    for (int i = 0; i < 3; ++i) press(ACT_DOWN);
    press(ACT_RIGHT);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_TRANSFER && state.tool == TOOL_PASTE);
    for (int i = 0; i < 3; ++i) press(ACT_UP);
    CHECK(state.row == ROW_BANK);
    press(ACT_CONFIRM);
    press(ACT_DOWN);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_EDIT && state.draft[17] == 0x81A0 && editor_dirty(&state));

    for (int i = 0; i < 3; ++i) press(ACT_DOWN);
    press(ACT_RIGHT);
    CHECK(state.tool == TOOL_UNDO);
    press(ACT_CONFIRM);
    CHECK(!editor_dirty(&state) && state.bank == 1 && state.swatch == 1);
}

static void player_changes(void) {
    begin(0);
    int active = 0;
    editor_players(&state, 0, 0, 0, &active);
    unsigned right = BUTTON(ACT_RIGHT);
    editor_players(&state, right, 0, 0, &active);
    CHECK(state.fighter == 52 && active == 0);
    /* P2 presses the same direction as P1. It is a new press for P2.
       P1's old held direction must not resume when P2 lets go. */
    editor_players(&state, right, right, 1, &active);
    CHECK(state.fighter == 0 && active == 1);
    for (int i = 0; i < 30; ++i) editor_players(&state, right, 0, 1, &active);
    CHECK(state.fighter == 0 && active == 1);
    editor_players(&state, 0, 0, 1, &active);
    editor_players(&state, BUTTON(ACT_CONFIRM), BUTTON(ACT_START), 1, &active);
    CHECK(state.screen == COLOR_LIST && active == 1);
    editor_players(&state, 0, 0, 1, &active);
    press(ACT_DOWN);
    press(ACT_DOWN);
    editor_players(&state, BUTTON(ACT_B1), BUTTON(ACT_CONFIRM), 1, &active);
    CHECK(state.index == 2 && state.screen == COLOR_EDIT && active == 1);
    editor_players(&state, BUTTON(ACT_B1), 0, 1, &active);
    CHECK(state.screen == COLOR_EDIT && active == 1);
    editor_players(&state, BUTTON(ACT_APPLY), 0, 0, &active);
    CHECK(state.screen == COLOR_RGB && active == 0);
}

static void dirty_and_retry(void) {
    begin(0);
    choose(3);   /* HK is 04 */
    adjust();
    press(ACT_CHANGE_COLOR);
    press(ACT_RIGHT);
    press(ACT_CONFIRM);   /* locked */
    CHECK(state.screen == COLOR_SWITCH && state.index == 3 && editor_dirty(&state));
    press(ACT_BACK);
    press(ACT_CHANGE_COLOR);
    press(ACT_LEFT);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_LEAVE);
    press(ACT_CONFIRM);   /* keep editing is safest */
    CHECK(state.screen == COLOR_EDIT && state.index == 3 && editor_dirty(&state));
    press(ACT_EDITOR_BACK);
    press(ACT_DOWN);
    CHECK(state.answer == LEAVE_SAVE);
    CHECK(color_store_load("unavailable/card.json"));
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_LEAVE && editor_dirty(&state) && state.notice);
    CHECK(color_store_load("test.json"));
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_LIST && color_store_has("A1", 0, 3));
    CHECK(color_store_load("test.json"));
    press(ACT_CONFIRM);
    CHECK(state.draft[1] == 0xF2A3 && !editor_dirty(&state));
    adjust();
    press(ACT_CHANGE_COLOR);
    press(ACT_LEFT);
    press(ACT_CONFIRM);
    press(ACT_UP);
    press(ACT_CONFIRM);   /* discard and switch */
    CHECK(state.index == 2 && !editor_dirty(&state) && state.screen == COLOR_EDIT);
    CHECK(state.draft[1] == 0xF1A2);
    adjust();
    press(ACT_SAVE);
    CHECK(color_store_has("A1", 0, 2) && !editor_dirty(&state));
    press(ACT_DOWN);
    press(ACT_DOWN);
    press(ACT_DOWN);
    press(ACT_LEFT);
    CHECK(state.tool == TOOL_SAVE);
    press(ACT_LEFT);
    press(ACT_CONFIRM);
    CHECK(state.screen == COLOR_COMPARE);
    press(ACT_BACK);
    press(ACT_LEFT);
    CHECK(state.tool == TOOL_RESTORE);
    press(ACT_APPLY);
    CHECK(editor_dirty(&state) && state.draft[1] == 0xF1A2);
    press(ACT_DOWN);
    CHECK(state.row == ROW_TOOLS);
    press(ACT_RIGHT);
    press(ACT_RIGHT);
    press(ACT_CONFIRM);
    CHECK(!color_store_has("A1", 0, 2) && color_store_has("A1", 0, 3));
}

int main(void) {
    char path[] = "/tmp/mvc2-edit-XXXXXX";
    CHECK(mkdtemp(path) && !chdir(path));
    for (int i = 0; i < 6; ++i) {
        factory[i][0] = 0xFE00;
        factory[i][1] = 0xF1A0 + i;
        factory[i][2] = 0x0123;
        factory[i][16] = 0xFF00;
        factory[i][17] = 0x8FFF;
    }
    CHECK(color_store_load("test.json"));
    access_and_release();
    rgb_and_banks();
    cursor_tools();
    player_changes();
    dirty_and_retry();
    color_store_reset();
    CHECK(!unlink("test.json") && !chdir("/") && !rmdir(path));
    return 0;
}
