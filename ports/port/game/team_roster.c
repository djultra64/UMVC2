#include <stddef.h>

#include "fighter.h"
#include "team_roster.h"

/* JWong 2022 costs from docs/GAME_MODES.md, plus HUD names. */
static const TeamFighter roster[PL_SERVBOT + 1] = {
    [PL_RYU] = { 1, "RYU" },
    [PL_ZANGIEF] = { 2, "ZANGIEF" },
    [PL_GUILE] = { 3, "GUILE" },
    [PL_MORRIGAN] = { 2, "MORRIGAN" },
    [PL_ANAKARIS] = { 2, "ANAKARIS" },
    [PL_STRIDER] = { 4, "STRIDER HIRYU" },
    [PL_CYCLOPS] = { 4, "CYCLOPS" },
    [PL_WOLVERINE] = { 1, "WOLVERINE" },
    [PL_PSYLOCKE] = { 4, "PSYLOCKE" },
    [PL_ICEMAN] = { 2, "ICEMAN" },
    [PL_ROGUE] = { 3, "ROGUE" },
    [PL_CAPTAIN_AMERICA] = { 2, "CAPTAIN AMERICA" },
    [PL_SPIDERMAN] = { 3, "SPIDER-MAN" },
    [PL_HULK] = { 3, "HULK" },
    [PL_VENOM] = { 1, "VENOM" },
    [PL_DOOM] = { 4, "DOCTOR DOOM" },
    [PL_TRON] = { 4, "TRON BONNE" },
    [PL_JILL] = { 2, "JILL" },
    [PL_HAYATO] = { 1, "HAYATO" },
    [PL_RUBY_HEART] = { 3, "RUBY HEART" },
    [PL_SONSON] = { 2, "SONSON" },
    [PL_AMINGO] = { 1, "AMINGO" },
    [PL_MARROW] = { 1, "MARROW" },
    [PL_CABLE] = { 5, "CABLE" },
    [PL_CHUN_LI] = { 0, "CHUN-LI" },
    [PL_MEGAMAN] = { 3, "MEGA MAN" },
    [PL_ROLL] = { 0, "ROLL" },
    [PL_AKUMA] = { 1, "AKUMA" },
    [PL_BB_HOOD] = { 2, "B.B. HOOD" },
    [PL_FELICIA] = { 1, "FELICIA" },
    [PL_CHARLIE] = { 2, "CHARLIE" },
    [PL_SAKURA] = { 3, "SAKURA" },
    [PL_DAN] = { 0, "DAN" },
    [PL_CAMMY] = { 4, "CAMMY" },
    [PL_DHALSIM] = { 3, "DHALSIM" },
    [PL_BISON] = { 2, "M. BISON" },
    [PL_KEN] = { 3, "KEN" },
    [PL_GAMBIT] = { 2, "GAMBIT" },
    [PL_JUGGERNAUT] = { 3, "JUGGERNAUT" },
    [PL_STORM] = { 5, "STORM" },
    [PL_SABRETOOTH] = { 2, "SABRETOOTH" },
    [PL_MAGNETO] = { 5, "MAGNETO" },
    [PL_SHUMA_GORATH] = { 1, "SHUMA-GORATH" },
    [PL_WAR_MACHINE] = { 4, "WAR MACHINE" },
    [PL_SILVER_SAMURAI] = { 3, "SILVER SAMURAI" },
    [PL_OMEGA_RED] = { 3, "OMEGA RED" },
    [PL_SPIRAL] = { 4, "SPIRAL" },
    [PL_COLOSSUS] = { 3, "COLOSSUS" },
    [PL_IRON_MAN] = { 5, "IRON MAN" },
    [PL_SENTINEL] = { 5, "SENTINEL" },
    [PL_BLACKHEART] = { 4, "BLACKHEART" },
    [PL_THANOS] = { 2, "THANOS" },
    [PL_JIN] = { 2, "JIN" },
    [PL_CAPTAIN_COMMANDO] = { 4, "CAPTAIN COMMANDO" },
    [PL_BONE_WOLVERINE] = { 1, "BONE WOLVERINE" },
    [PL_SERVBOT] = { 0, "SERVBOT" },
};

const TeamFighter *team_fighter(int id) {
    if (id < PL_RYU || id > PL_SERVBOT || (id >= PL_ABYSS1 && id <= PL_ABYSS3))
        return NULL;
    return &roster[id];
}

const char *team_name(int id) {
    const TeamFighter *fighter = team_fighter(id);
    return fighter ? fighter->name : "";
}
