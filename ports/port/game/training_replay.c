/* The training mode's recording of the dummy, and its input delay (training_replay.h).
   pl_sw_copy runs on every frame, the pause's included, and before the pause is opened or closed. So a frame's input is
   only offered here, and counts as used once fight_frame shows that the fight ran it. */
#include "player.h"
#include "team_match.h"
#include "training_replay.h"

enum {
    SIDES = 2,
    SLOTS = 3,
    TAUNT = 1,          /* the taunt's own button, in a bit the game's keys leave free */
    SIDEWAYS = KEY_LEFT | KEY_RIGHT,
    BUTTONS = KEY_START | KEY_BUTTON | TAUNT,
    LEAD_MAX = 8        /* more than the longest turbo cycle */
};

extern Uint8 pl_taunt_sw[SIDES];    /* system.c */

static struct {
    int mode;
    int started;        /* RECORD: the fight has gone on, so the next pause ends it */
    int writing;        /* RECORD: the first input came, and took the place of what was recorded */
    int length, position;
    int lead;           /* neutral frames given before this pass */
    int mirrored;       /* this pass began facing the other way */
    int active;
    /* where the recording began: the dummy's facing, and the turbo's extra frames */
    int dir, rate, phase;
    Uint16 ignore;      /* RECORD: buttons held since the menu */
    Uint16 tape[TRAINING_REPLAY_FRAMES];
} train_replay;

static struct {
    int frames;
    Uint16 line[SIDES][TRAINING_DELAY_MAX];     /* the last inputs, the newest first */
} train_delay;

/* the frame offered to the fight */
static struct {
    int waiting;
    int known;          /* last[] is what the fighters had on the frame before */
    int lead;           /* the dummy was given a neutral frame, not one of the recording */
    int dir, rate, phase;
    Sint16 frame;
    Uint16 in[SIDES];
    Uint16 dummy;       /* RECORD: what the dummy was given */
    Uint16 now[SIDES], last[SIDES];
} train_offer;

static int in_training(void)
{
    return Sys->home_mode == HOME_TRAINING && Sys->game_status == 96;
}

static void mode_start(int mode)
{
    /* the pad changes hands: what is on its way must not reach the other fighter */
    if (mode == TRAINING_REPLAY_RECORD || train_replay.mode == TRAINING_REPLAY_RECORD)
        memset(train_delay.line, 0, sizeof train_delay.line);
    train_replay.mode = mode;
    train_replay.started = train_replay.writing = train_replay.active = 0;
    train_replay.position = train_replay.lead = 0;
    train_replay.ignore = BUTTONS;
    train_offer.waiting = train_offer.known = 0;
}

/* The fight ended or starts again: a recording is done, and a replay begins with the next one. */
static void fight_over(void)
{
    int recorded = train_replay.mode == TRAINING_REPLAY_RECORD && train_replay.started;

    memset(train_delay.line, 0, sizeof train_delay.line);
    mode_start(recorded ? TRAINING_REPLAY_OFF : train_replay.mode);
}

static void record_frame(Uint16 sample)
{
    train_replay.started = 1;
    if (!train_replay.writing) {
        if (!sample)
            return;
        train_replay.writing = 1;
        train_replay.length = 0;
        train_replay.dir = train_offer.dir;
        train_replay.rate = train_offer.rate;
        train_replay.phase = train_offer.phase;
    }
    train_replay.tape[train_replay.length++] = sample;
    train_replay.position = train_replay.length;
    if (train_replay.length == TRAINING_REPLAY_FRAMES)
        mode_start(TRAINING_REPLAY_OFF);
}

static void play_frame(void)
{
    if (train_offer.lead) {
        ++train_replay.lead;
        return;
    }
    if (++train_replay.position < train_replay.length)
        return;
    train_replay.position = train_replay.lead = 0;
    if (train_replay.mode == TRAINING_REPLAY_PLAY)
        mode_start(TRAINING_REPLAY_OFF);
}

/* The fight ran the frame offered. */
static void frame_used(void)
{
    train_offer.waiting = 0;
    train_offer.known = 1;
    for (int side = 0; side < SIDES; ++side) {
        Uint16 *line = train_delay.line[side];
        for (int i = TRAINING_DELAY_MAX - 1; i > 0; --i)
            line[i] = line[i - 1];
        line[0] = train_offer.in[side];
        train_offer.last[side] = train_offer.now[side];
    }
    if (train_replay.mode == TRAINING_REPLAY_RECORD)
        record_frame(train_offer.dummy);
    else if (train_replay.mode != TRAINING_REPLAY_OFF)
        play_frame();
}

/* The recording has no pause in it, nor the button that closed the menu until it is let go. */
static Uint16 record_input(int side, Uint16 sample)
{
    if (sw_work[side].now & KEY_START)
        sample &= ~KEY_START;
    if (pause_work.pause_flag)
        train_replay.ignore = BUTTONS;
    train_replay.ignore &= sample;
    return sample & ~train_replay.ignore;
}

/* Each pass starts from a neutral frame, so that a button held at both ends is pressed again, and at the point of the
   turbo's cycle where the recording began, so that the same frames count twice. */
static Uint16 play_input(void)
{
    Uint16 sample;

    train_offer.lead = 0;
    if (!train_replay.position) {
        int out_of_step = train_replay.rate && train_replay.rate == train_offer.rate
            && train_replay.phase != train_offer.phase;
        if (!train_replay.lead || (out_of_step && train_replay.lead < LEAD_MAX)) {
            train_offer.lead = 1;
            return 0;
        }
        train_replay.mirrored = train_replay.dir != train_offer.dir;
    }
    sample = train_replay.tape[train_replay.position];
    if (train_replay.mirrored && (sample & SIDEWAYS) && (sample & SIDEWAYS) != SIDEWAYS)
        sample ^= SIDEWAYS;
    return sample;
}

static void pad_give(int side, Uint16 sample)
{
    SW_WORK *pad = &pl_work[side].pad_sw;

    if (train_offer.known)
        pad->old = train_offer.last[side];
    pad->now = sample & ~TAUNT;
    pad->on = pad->now & ~pad->old;
    pad->off = pad->old & ~pad->now;
    pl_taunt_sw[side] = sample & TAUNT;
    for (int slot = 1; slot < SLOTS; ++slot) {
        if (team_has_slot(side, slot))
            pl_work[side + SIDES * slot].pad_sw = *pad;
    }
}

int host_training_input_step(void)
{
    int recording, player, dummy;

    train_replay.active = 0;
    if ((train_replay.mode == TRAINING_REPLAY_OFF && !train_delay.frames) || !in_training()) {
        train_offer.waiting = train_offer.known = 0;
        return 0;
    }
    if (vs_sys_work.vs_st != VS_FIGHT) {
        fight_over();
        return 0;
    }
    if (train_offer.waiting && vs_sys_work.fight_frame != train_offer.frame) {
        if (vs_sys_work.fight_frame == (Sint16)(train_offer.frame + 1))
            frame_used();
        else
            fight_over();
    }
    if (train_replay.mode != TRAINING_REPLAY_OFF && (!host_training_replay_ready()
            || (train_replay.mode == TRAINING_REPLAY_RECORD && train_replay.started && pause_work.pause_flag)))
        mode_start(TRAINING_REPLAY_OFF);

    recording = train_replay.mode == TRAINING_REPLAY_RECORD;
    for (int side = 0; side < SIDES; ++side) {
        Uint16 sample = pl_work[side].pad_sw.now | (pl_taunt_sw[side] ? TAUNT : 0);

        train_offer.in[side] = 0;
        if (!(Sys->entry_side & 1 << side))
            continue;
        if (recording)
            sample = record_input(side, sample);
        train_offer.in[side] = sample;
        if (train_delay.frames && !recording)
            pad_give(side, train_delay.line[side][train_delay.frames - 1]);
    }
    if (train_replay.mode != TRAINING_REPLAY_OFF) {
        player = training_work.side - 1;
        dummy = player ^ 1;
        train_offer.dir = vs_sys_work.team_w[dummy][0]->pl_dir;
        train_offer.rate = vs_sys_work.speed_rate;
        train_offer.phase = vs_sys_work.speed_cnt;
        if (recording) {
            train_offer.dummy = train_offer.in[player];
            if (train_delay.frames)
                train_offer.dummy = train_delay.line[player][train_delay.frames - 1];
            pad_give(player, 0);
            pad_give(dummy, train_offer.dummy);
        } else {
            pad_give(dummy, play_input());
        }
        train_replay.active = 1;
    }
    for (int side = 0; side < SIDES; ++side)
        train_offer.now[side] = pl_work[side].pad_sw.now;
    train_offer.frame = vs_sys_work.fight_frame;
    train_offer.waiting = 1;
    return train_replay.active;
}

void host_training_replay_reset(void)
{
    memset(&train_replay, 0, sizeof train_replay);
    memset(&train_delay, 0, sizeof train_delay);
    memset(&train_offer, 0, sizeof train_offer);
}

void host_training_replay_set(int mode)
{
    if (mode < TRAINING_REPLAY_OFF || mode > TRAINING_REPLAY_LOOP || mode == train_replay.mode)
        return;
    if (!host_training_replay_ready() || (mode >= TRAINING_REPLAY_PLAY && !train_replay.length))
        mode = TRAINING_REPLAY_OFF;
    mode_start(mode);
}

int host_training_replay_mode(void)
{
    return train_replay.mode;
}

int host_training_replay_length(void)
{
    return train_replay.length;
}

int host_training_replay_position(void)
{
    return train_replay.position;
}

int host_training_replay_ready(void)
{
    return in_training() && !training_work.dummy_mode && (training_work.side == 1 || training_work.side == 2);
}

int host_training_replay_active(void)
{
    return train_replay.active;
}

void host_training_delay_set(int frames)
{
    if (frames < 0)
        frames = 0;
    if (frames > TRAINING_DELAY_MAX)
        frames = TRAINING_DELAY_MAX;
    if (frames == train_delay.frames)
        return;
    train_delay.frames = frames;
    memset(train_delay.line, 0, sizeof train_delay.line);
}

int host_training_delay(void)
{
    return train_delay.frames;
}

/* pl_sw_copy has run on this frame. While the pad moves the dummy its own fighter holds nothing, so start always ends the
   recording, and is no taunt with light kick. */
int host_training_pad(int side)
{
    if (train_offer.waiting && train_delay.frames && train_replay.mode != TRAINING_REPLAY_RECORD
            && Sys->entry_side & 1 << side)
        return train_offer.in[side];
    return pl_work[side].pad_sw.now;
}
