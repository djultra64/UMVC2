/* Ultimate timing, input and movement changes of Strider, Dhalsim, Blackheart, Zangief, Bison, Jin, Venom,
   Mega Man, Amingo and Dan, run against the game's own files.

   Built as the other native command tests are (HOST_PORT TARGET_DC, -ffunction-sections, --gc-sections, the
   game's include and src folders, ports/port/include and this folder). Sources: src/pl_com.c, s_pl05.c,
   s_pl26.c, s_pl01.c, s_pl37.c, shl15_00.c and port/game/shl23_00_host.c as objects; s_pl25.c, s_pl35.c,
   s_pl0e.c and s_pl1c.c are included by um_dhalsim.c, um_misc.c, um_venom.c and um_megaman.c to reach their
   static routines; um_stubs.c holds the stubs. The game's own animation stepper is copied there. */
#include "um_common.h"

int main(void)
{
    int bad = 0;

    bad += um_input();
    printf("input: %d failure(s)\n", bad);
    bad = um_dhalsim();
    printf("dhalsim: %d failure(s)\n", bad);
    bad = um_zangief();
    printf("zangief: %d failure(s)\n", bad);
    bad = um_venom();
    printf("venom: %d failure(s)\n", bad);
    bad = um_megaman();
    printf("megaman: %d failure(s)\n", bad);
    bad = um_misc();
    printf("misc: %d failure(s)\n", bad);
    return um_failures != 0;
}
