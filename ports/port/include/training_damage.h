#ifndef TRAINING_DAMAGE_H
#define TRAINING_DAMAGE_H

typedef struct {
    int hits;
    int damage;
    int last_hit;
    int max_damage;
    int max_hits;
    int max_hit;
    int stun;
    int stun_damage;
} TrainingDamage;

void host_training_damage_tick(void);
void host_training_damage_reset(void);
const TrainingDamage *host_training_damage(int player);

/* The combo hook runs before the native side counter is incremented. */
void host_training_damage_hits(int player, int count, int new_combo);
void host_training_damage_contact(int player, int damage, int stun, int combo_active);

#endif
