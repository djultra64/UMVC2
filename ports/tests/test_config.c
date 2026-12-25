/* This executable runs with APPIMAGE pointing into a temporary profile, never a real install. */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "naomi_host.h"
#include "input_sdl.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static int ticks(int count) {
    while (count-- > 0)
        if (!config_tick())
            return 0;
    return 1;
}

static int defer_test(void) {
    struct stat before, after;

    config_defer(1);
    CHECK(stat("umvc2.cfg", &before) == 0);
    CHECK(config_set("extra 4", "new"));
    CHECK(ticks(20));
    CHECK(config_set("batch", "two"));
    CHECK(ticks(29));
    CHECK(config_set("batch", "two")); /* An unchanged value leaves the deadline intact. */
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino == after.st_ino);
    CHECK(config_tick());
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino != after.st_ino);
    before = after;
    CHECK(config_set("extra 4", "new") && ticks(60));
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino == after.st_ino);

    CHECK(chmod("umvc2.cfg", 0444) == 0);
    CHECK(config_set("batch", "blocked"));
    CHECK(ticks(29) && !config_tick());
    CHECK(chmod("umvc2.cfg", 0600) == 0);
    CHECK(config_set("batch", "latest"));
    CHECK(ticks(60));
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino == after.st_ino);
    CHECK(strcmp(config_get("batch"), "latest") == 0);
    CHECK(config_flush());
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino != after.st_ino);

    before = after;
    CHECK(config_set("restart", "saved") && ticks(2));
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino == after.st_ino);
    CHECK(config_flush());
    CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino != after.st_ino);
    return 0;
}

int main(int argc, char **argv) {
    int side, action;
    CHECK(strcmp(game_title(), "Ultimate Marvel Vs. Capcom 2") == 0);
    config_read();
    if (argc == 2 && !strcmp(argv[1], "defer"))
        return defer_test();
    if (argc == 2 && !strcmp(argv[1], "restart")) {
        const char *batch = config_get("batch");
        const char *restart = config_get("restart");
        CHECK(batch && strcmp(batch, "latest") == 0);
        CHECK(restart && strcmp(restart, "saved") == 0);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "retry")) {
        if (chmod("umvc2.cfg", 0444) || config_set("extra 4", "new") ||
            config_set("new setting", "pending") || config_flush() ||
            strcmp(config_get("extra 4"), "new") || strcmp(config_get("new setting"), "pending"))
            return 1;
        if (chmod("umvc2.cfg", 0600) || !config_flush() || !config_flush())
            return 1;
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "protected"))
        return config_set("extra 4", "new") || config_flush();
    for (side = 0; side < 2; ++side) {
        for (action = 0; action < ACTIONS; ++action) {
            input_defaults(side, action);
        }
    }
    input_load();
    if (argc == 2 && !strcmp(argv[1], "write")) {
        if (bindings[0][4][0].type != BIND_KEY || bindings[0][4][0].code != SDL_SCANCODE_Q ||
            bindings[1][5][0].type != BIND_BUTTON || bindings[1][5][0].code != SDL_GAMEPAD_BUTTON_NORTH) {
            fputs("Old keyboard or gamepad binding did not load\n", stderr);
            return 1;
        }
        struct stat before, after;
        CHECK(stat("umvc2.cfg", &before) == 0);
        config_defer(1);
        for (side = 0; side < 2; ++side) {
            for (action = 0; action < ACTIONS; ++action) {
                BINDING *slots = bindings[side][action];
                memset(slots, 0, sizeof bindings[side][action]);
                slots[0] = (BINDING){ BIND_KEY, SDL_SCANCODE_A + (action + side) % 26, 0 };
                slots[1] = (BINDING){ BIND_BUTTON, SDL_GAMEPAD_BUTTON_WEST, 0 };
            }
            input_save(side);
        }
        CHECK(ticks(29));
        CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino == after.st_ino);
        CHECK(config_tick());
        CHECK(stat("umvc2.cfg", &after) == 0 && before.st_ino != after.st_ino);
        return 0;
    }
    for (side = 0; side < 2; ++side) {
        for (action = 0; action < ACTIONS; ++action) {
            BINDING *slots = bindings[side][action];
            if (slots[0].type != BIND_KEY || slots[0].code != SDL_SCANCODE_A + (action + side) % 26 ||
                slots[1].type != BIND_BUTTON || slots[1].code != SDL_GAMEPAD_BUTTON_WEST ||
                slots[2].type != BIND_NONE) {
                fprintf(stderr, "Lost player %d action %s\n", side + 1, input_actions[action].name);
                return 1;
            }
        }
    }
    return 0;
}
