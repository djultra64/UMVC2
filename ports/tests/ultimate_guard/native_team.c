#include "pl_team.c"

void fixture_ko_entry(PLAYER_WORK *outgoing)
{
    change_next(outgoing);
}

void fixture_voluntary_tag(PLAYER_WORK *outgoing)
{
    change_tag(outgoing);
}

void fixture_snapback(PLAYER_WORK *outgoing)
{
    change_snap(outgoing);
}

void fixture_dhc(PLAYER_WORK *outgoing)
{
    change_delay(outgoing);
}
