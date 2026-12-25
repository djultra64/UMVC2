#include "hit.c"

void fixture_record_hit_list(void)
{
    hit_work_next();
}

int fixture_beam_reaches(PLAYER_WORK *beam, PLAYER_WORK *victim)
{
    victim->hit_box_no = 0;
    hit_ck_work(beam, victim);
    return victim->hit_box_no != 0;
}
