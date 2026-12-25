#ifndef FIGHTER_MODS_H
#define FIGHTER_MODS_H
#include "fighter_roster.h"

void host_fighter_scan(const char* stages_dir, const char* fighters_dir);
void host_fighter_prepare_art(void);
unsigned host_fighter_available(void);       /* installed, complete, independent of the current game */
void host_fighter_select(int local, unsigned unlocked);
unsigned host_fighter_cells(void);
int host_fighter_pick(int work, int current);
const FighterDef* host_fighter_def(int id);
int host_fighter_id(int work);                /* current pl_work[work].load_type */
int host_fighter_work(int work);              /* true for an addition active in this local session */
unsigned char* host_fighter_data(int work);   /* mutable, separate even for a mirror match */
int host_fighter_owns(const void* p);
const FighterDef* host_fighter_source(const void* p);  /* profile for a pointer into a loaded image */
long host_fighter_file_size(int id, const char* name);
long host_fighter_file_read(int id, const char* name, void* buf, long max);

#endif
