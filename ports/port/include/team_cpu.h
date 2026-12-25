#ifndef TEAM_CPU_H
#define TEAM_CPU_H

#include <stdint.h>
#include "port_session.h"

/* Encounter zero is the first ordinary Arcade opponent. Bosses stay native. */
int team_cpu_size(int rules, unsigned encounter);

/* Complete and validate a trio. Keep the existing picks.
   Try optional focus before alternatives. Defeated uses fighter
   IDs as bits. On success the draft is ready; on failure it is untouched. */
int team_cpu_complete(int rules, TeamDraft *draft, int size, uint32_t seed,
                      uint64_t defeated, const TeamPick *focus);

#endif
