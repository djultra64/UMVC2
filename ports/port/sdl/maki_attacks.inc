/* PL24 has one attack bank, and its rows keep their numbers after the
   eighteen normals. Row zero is empty and holds the snapback. */
_Static_assert((int)MK_AT_CORNER < ATT_ROWS, "PL24 attack bank overflow");
enum { MK_SPRITES = 640, MK_CELLS = 3467 };

static Rule maki_rule(int g, int k, Rule r) {
    static const uint8_t entrances[] = {36, 80, 81, 82}, throws[] = {2, 53, 22};
    if (g == 9 && k == 2) r.sno = 14;
    if (g == 15) r = (Rule){g, k, M_NATIVE, SRC_O, throws[k], F_EVENTS};
    if (g == 18) r.sno = entrances[k];
    if (g == 19) r.sno = 44 + k;
    if (g == 20 && k == 8) r.sno = 23;
    if (g == MK_NORMAL) {
        r = (Rule){g, k, M_NATIVE, SRC_A, k, F_ATTACK};
        switch (k) {
        case MK_SNAP_POSE: r.sno = 5; break;
        case MK_DODGE_P: r.src = SRC_N; r.sno = 71; break;
        case MK_DODGE_K: r.src = SRC_N; r.sno = 72; break;
        case MK_CHAIN_MISS: r.src = SRC_N; r.sno = 56; break;
        case MK_TENGU_M: case MK_TENGU_H: r.mode = M_RAW; r.src = SRC_O; r.sno = 4; break;
        case MK_AIR_RAKUYO_2: case MK_AIR_RAKUYO_3: r.mode = M_RAW; r.src = SRC_O; r.sno = 38; break;
        case MK_TAG_KICK: r.sno = 22; break;
        case MK_TAG_OUT: r.src = SRC_N; r.sno = 45; r.flags = 0; break;
        default: break;
        }
    }
    return r;
}

/* Her second jump-in kick keeps its last active frame out until it lands,
   like the first. Both tag-out gestures are fitted to the native length. */
static void maki_policy(int g, int k, FramePolicy* p) {
    if (g == MK_NORMAL && k == MK_TAG_KICK) {
        p->variant = INCOMING_TAG;
        p->hold = MK_TAG_TICKS;
    }
    if ((g == 24 && k == 0) || (g == MK_NORMAL && k == MK_TAG_OUT)) p->variant = TAG_GESTURE;
}

/* The throw box an own animation puts out on its marked frames. */
static int maki_grab(int g, int k) {
    if (g == 21) return k == 3 ? 74 : k == 4 ? 77 : k == 27 ? 47 : k == 38 ? 48 : 0;
    return k == MK_TENGU_M ? 78 : k == MK_TENGU_H ? 79 : k == MK_AIR_RAKUYO_2 ? 49 : k == MK_AIR_RAKUYO_3 ? 50 : 0;
}

/* Tengu Daoshi marks the frame with its event byte, the others with prm. */
static int maki_grabs(int row, const CvFrame* f) {
    if (!row) return 0;
    return row >= 77 && row <= 79 ? f->type == 1 : f->prm == 1;
}

/* The two light parts a PL24 body frame may carry. shl36_ef.c gives the
   "free" part a lower prio_level than hers, which is in front, and the
   "efct" part a higher one. No frame has both. */
static int maki_mark(Ctx* c, const CvFrame* f) {
    int front = c->s->tbl[f->frame + 18], behind = c->s->tbl[f->frame + 19];
    int mark = behind ? behind | MK_LIGHT_BEHIND : front;
    if ((front && behind) || ((front | behind) & MK_LIGHT_BEHIND) || !maki_light_valid(mark))
        return fail(c, "invalid PL24 light at %u", f->frame);
    return mark;
}

static int maki_frame_ok(const Ctx* c, const CvFrame* f) {
    return f->no >= -1 && f->no < c->nspr && f->atck < MK_BODY_ROWS && f->hit < c->hit_fb_n && f->grip < MK_GRIPS;
}

enum { MKR_HIT, MKR_LAUNCH, MKR_STAGGER, MKR_FIRST, MKR_HELD, MKR_RELEASE };

static int maki_reaction(int i) {
    if (i == 37 || i == 38 || i == 47) return MKR_FIRST;        /* the contact before a grab */
    if (i == 41 || (i >= 69 && i <= 73) || (i >= 77 && i <= 82)) return MKR_HELD;
    if (i == 39 || i == 40 || i == 42 || i == 45 || i == 68 || i == 83 ||
        (i >= 48 && i <= 50) || (i >= 74 && i <= 76)) return MKR_RELEASE;
    if ((i >= 56 && i <= 64) || (i >= 84 && i <= 86) || (i >= 88 && i <= 91) ||
        i == 51 || i == 52 || i == 93 || i == 94 || i == 96 || i == 97) return MKR_STAGGER;
    if (i == 65 || i == 87 || i == 92 || i == 53 || i == 95 || i == 98 || i == 54 ||
        (i >= 32 && i <= 36) || i == 46 || i == 66 || i == 67) return MKR_LAUNCH;
    return MKR_HIT;
}

static void maki_stagger(uint8_t* out, int ticks) {
    out[1] = 19;                         /* the engine's timed stagger */
    out[6] = (uint8_t)ticks;
    out[7] = 0;
}

static void maki_fixed(Ctx* c) {
    for (int i = 1; i < MK_BODY_ROWS; i++) {
        const uint8_t* cv = c->s->hit + c->hit_data + 32 * i;
        uint8_t* out = c->att[MK_AT_BODY + i];
        int what = maki_reaction(i);
        int hyper = (i >= 48 && i <= 54) || (i >= 56 && i <= 65) || (i >= 74 && i <= 76) ||
                    (i >= 80 && i <= 82) || (i >= 84 && i <= 98) || (i >= 71 && i <= 73);
        int grab = what == MKR_HELD || what == MKR_RELEASE;
        int special = (i >= 32 && i <= 38) || i == 46 || i == 47 || i == 66 || i == 67;
        int rising = i == 35 || i == 36 || i == 66 || i == 67 || i == 65 || i == 87 || i == 92;
        int kick = cv[15] >= 3 && cv[15] <= 5;
        int power = cv[8] & 127;
        int stop = cv[16] >= 1 && cv[16] <= 16 ? cv[16] : 8;
        int strength = cv[9] < 3 ? cv[9] + 1 : 3;
        int guard = cv[21] == 1 ? 4 : cv[21] == 2 ? 2 : 0;
        int launch = what == MKR_LAUNCH || what == MKR_RELEASE;
        int pct = hyper ? 165 : grab ? 185 : special ? 122 : 100;
        /* High-tier routes have more hits or a bigger release. Tune their
           dedicated rows separately from the one-bar starters. */
        if (i == 51 || i == 52 || i == 54 || (i >= 88 && i <= 92) || i == 62 || i == 63 || i == 64)
            pct = 145;
        if ((i >= 74 && i <= 76) || (i >= 80 && i <= 82)) pct = 140;
        int kind = (hyper ? 0x20 : grab ? 8 : special ? 0x10 : 0) | (grab ? 0 : guard);
        if (i == 39) power = 18, pct = 100;          /* the source does all of this throw's damage later */
        /* The hop throw's 24 points: 18 in the slam and 6 with the release,
           so the corner release can give the last ones up. */
        if (i == 41) power = 18, pct = 100;
        if (i == 83) power = 6, pct = 100;
        if (what == MKR_STAGGER) strength = 2;
        if (launch) strength = 3;
        impact(out, power * pct / 100, launch, kind, strength, kick, stop,
               rising ? 29 : launch ? 27 : 25, launch ? 10 : hyper ? 0 : 4);
        if (!power) out[0] = 0;
        if ((cv[8] & 0x80) && what == MKR_HELD) out[18] |= 0x20;     /* NO_KO until the release */
        if (what == MKR_STAGGER) maki_stagger(out, 10);
        if (what == MKR_FIRST) maki_stagger(out, 14);
        if (i == 99) maki_stagger(out, 22);          /* MP, HP, then the kick or the throw */
        out[MK_CONTACT_BYTE] = cv[14];
    }
    tag_attack(c->att[MK_AT_TAG]);
    impact(c->att[MK_AT_SNAP], 10, 12, 0x10, 3, 0, 10, 25, 12);
    impact(c->att[MK_AT_AIR], 18, 1, 8, 3, 1, 8, 21, 10);
    /* Row 83 lets the rival recover in the air. Beside the end of the stage
       they fall all the way and stay down a little longer, so a low kick can
       still reach them. That release does no damage of its own. */
    memcpy(c->att[MK_AT_CORNER], c->att[MK_AT_BODY + 83], ATT_SIZE);
    c->att[MK_AT_CORNER][0] = 0;
    c->att[MK_AT_CORNER][6] = 60;
    c->att[MK_AT_CORNER][7] = 20;
    /* A single low kick in an assist. The point version staggers into
       a throw that a partner cannot perform. */
    impact(c->att[MK_AT_ASSIST_SLIDE], 12, 1, 0x14, 2, 1, 8, 27, 10);
}
