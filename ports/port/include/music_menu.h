/* The host's local music browser. The game owns the cursor, the host draws the
   track names directly from the catalog. No file changes or audio commands. */
#ifndef MUSIC_MENU_H
#define MUSIC_MENU_H
#ifdef __linux__
#define MUSIC_MENU_TITLE "MUSIC"
#define MUSIC_MENU_HINT "CUSTOMIZE MUSIC, OUTPUT, VOLUME AND EFFECTS."
enum { OPT_GO_MUSIC = 0x400, MUSIC_BROWSE = 3 };
enum { MUSIC_SETUP, MUSIC_FILES, MUSIC_SCREENS, MUSIC_STAGES, MUSIC_PAGES = MUSIC_STAGES + 4 };
int host_music_formats(void);
void host_music_draw(int page, int format, float dx, float dy);
#else
#define MUSIC_MENU_TITLE "SOUND"
#define MUSIC_MENU_HINT "THE SOUND OUTPUT AND VOLUME."
#endif
#endif
