/* Local profile operations. The game produces both Dreamcast file images. The
   host commits them together, without advancing the simulation during Retry. */
#ifndef PORT_PROFILE_H
#define PORT_PROFILE_H

int host_profile_store(const char *system_name, const void *data, int blocks,
                       const char *exec_name, const void *export_data);
int host_profile_stage(const char *system_name, const void *data, int blocks,
                       const char *exec_name, const void *export_data);
int host_profile_export(const char *system_name, const void *system_data, int system_blocks,
                        const char *exec_name, const void *exec_template, const void *export_data);
int dc_vmu_tick(void);
int dc_vmu_unsaved(void);
int host_profile_flush(void);
int host_profile_disabled(void);
void host_profile_temporary(void);

int vms_profile_save(int deferred);
int vms_profile_export(void);
void vms_profile_finish(void);
void vms_profile_fight(int team_won);
extern int result_points, result_bonus;

#endif
