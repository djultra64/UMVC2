#ifndef ULTIMATE_POWERS_H
#define ULTIMATE_POWERS_H

struct HIT_DATA;
struct PLAYER_WORK;

void ultimate_powers_reset(void);
void ultimate_powers_step(void);
int ultimate_sakura_teleport_start(const struct PLAYER_WORK *sakura);

int ultimate_hayato_dhc_cost(struct PLAYER_WORK *out,
                            const struct PLAYER_WORK *in);
void ultimate_dhc_prepay(const struct PLAYER_WORK *in, int cost);
int ultimate_dhc_charge(const struct PLAYER_WORK *in, int cost);
int pl12_free_ck(struct PLAYER_WORK *hayato);
void ultimate_hayato_end_field(struct PLAYER_WORK *hayato);

enum { ULTIMATE_THANOS_AIR_THROW = 2, ULTIMATE_THANOS_AIR_THROW_REACTION = 16 };
struct HIT_DATA *ultimate_thanos_air_throw_data(const struct PLAYER_WORK *victim);
int ultimate_caught_defense(const struct PLAYER_WORK *victim);

#endif
