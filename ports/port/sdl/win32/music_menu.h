/* Windows has the local music and its page too. The shared header (include/music_menu.h) asks for Linux, and it is
   one of the files the netplay id is made from: this one, found first, takes its Linux side and leaves it as it is.
   To be replaced by a proper guard there at the next version, when both platforms are rebuilt */
#ifdef __linux__
#include_next "music_menu.h"
#else
#define __linux__ 1
#include_next "music_menu.h"
#undef __linux__
#endif
