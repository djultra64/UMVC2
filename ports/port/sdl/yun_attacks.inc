/* PL2C fits both source tables into the host's seven-bit attack IDs.
   Row zero is empty in each bank. The first free slot is the snapback. */
_Static_assert((int)YN_AT_TAG < ATT_ROWS, "PL2C attack bank overflow");

static Rule yun_rule(int g, int k, Rule r) {
    static const uint8_t entrances[] = {36, 80, 81, 82, 83, 84, 85};
    if (g == 9 && k == 2) r.sno = 14;
    if (g == 15 && k < 2) r.sno = 2 - k;
    if (g == 18) r.sno = entrances[k];
    if (g == 19) r.sno = 44 + k;
    if (g == 20 && k == 8) r.sno = 22;
    if (g == YN_NORMAL) {
        if (k == YN_CLOSE_HP || k == YN_FAR_HK)
            r = (Rule){g, k, M_NATIVE, SRC_N, k == YN_CLOSE_HP ? 71 : 72, F_ATTACK};
        else r = (Rule){g, k, M_NATIVE, SRC_A, k == YN_SNAP_POSE ? 5 : k, F_ATTACK};
    }
    return r;
}

/* Cover the shoulder on the dash punch, the lower end of the throw
   and the moving shin only on the first active upkick frame. These
   meet the shortest standing opponents without widening the attacks. */
static void yun_reach(Ctx* c, int16_t* v, int row, int first) {
    const int16_t* b = c->box[v[0]];
    if ((row >= 33 && row <= 35) || row == 74)
        v[0] = (int16_t)box_alloc(c, b[0], b[1], b[2] + 9, b[3] + 9);
    /* Hiten can meet a launched opponent at the knee above the boot.
       Keep the second box inside the dive's existing horizontal reach. */
    if (row == 82)
        v[1] = (int16_t)box_alloc(c, b[0] + 6, 10, b[2] - 33, 16);
    if (first && row >= 39 && row <= 41)
        v[1] = (int16_t)box_alloc(c, b[0], 12, -49, 15);
}

static void yun_fixed(Ctx* c) {
    for (int i = 1; i < YN_BODY_ROWS; i++) {
        const uint8_t* cv = c->s->hit + c->hit_data + 32 * i;
        uint8_t* out = c->att[YN_AT_BODY + i];
        int rush = i >= 53 && i <= 70;
        int last = i == 56 || i == 62 || i == 70;
        int palm = i >= 50 && i <= 52;
        int paired = i >= 75 && i <= 82;
        int hyper = rush || palm || paired;
        int rising = (i >= 39 && i <= 41) || i == 83;
        int special = (i >= 33 && i <= 44) || rising;
        int kick = (cv[15] >= 3 && cv[15] <= 5) || i == 45;
        int launch = last || rising || i == 52 || i == 81 || i == 46 ||
                     (i >= 36 && i <= 38) || (i >= 42 && i <= 44);
        int power = cv[8] & 127;
        int stop = cv[16] >= 1 && cv[16] <= 16 ? cv[16] : 8;
        int strength = cv[9] < 3 ? cv[9] + 1 : 3;
        int guard = i == 45 || i == 71 || i == 85 ? 2 : 0;
        int kind = (hyper ? 0x20 : special ? 0x10 : 0) | guard;
        /* Sourai Rengeki plays its longest version (63 to 70) for one bar and
           inside combos. Its eight blows add up to the short version's damage. */
        int pct = hyper ? (i >= 53 && i <= 56 ? 195 : i >= 63 && i <= 70 ? i >= 68 ? 100 : 94 : 180) : special ? 110 : 100;
        if (i == 48 || i == 74) {
            kind = 8;
            launch = 1;
            pct = 185;
        }
        if (hyper && !launch && stop > 6) stop = 6;
        impact(out, power * pct / 100, launch, kind, strength, kick, stop,
               rising ? 29 : launch ? 27 : 25, launch ? 10 : hyper ? 0 : 4);
        if (!power) out[0] = 0;
        /* Random stun would replace a paired hit with a dizzy launch
           after a long air chain, before the brothers' finishing blow. */
        if (paired) out[4] = 0;
        if (cv[8] & 0x80) out[18] |= 0x20;
        if (i >= 33 && i <= 35) {
            /* Zesshou Hohou. Light and medium push back like any strong
               blow, and yn_punch_recoil keeps Yun safe. A rival struck in
               the air recovers only on reaching the floor. The heavy
               version (21) knocks down with no recovery at all. The arc
               ignores the speed of Yun's hop. */
            out[1] = 0x40 | (i == 35 ? 21 : 0);
            out[4] = 0;  /* A dizzy launch would replace the reaction. */
            out[6] = 60;
            out[8] = i == 35 ? 28 : 29;
            /* The medium hop lands six ticks later. Give an airborne
               target the extra travel instead of holding a grounded pose. */
            out[9] = i == 35 ? 8 : i == 34 ? 11 : 10;
        }
        if (i == 72) {
            /* MP -> HP -> back+HP: do not push the opponent out of
               range during the single 28-dot step into the finisher. */
            out[1] = 19;
            out[6] = 22;
            out[7] = 0;
        }
        if (hyper && !launch) {
            /* Even the damage-free dive (82) needs stagger. Air recovery
               at floor height would otherwise reset the counter before
               Yun can catch the opponent on the next step. */
            out[1] = 19;
            out[6] = 8;
            out[7] = 0;
        }
    }
    /* The descending kick must connect before Yang can start his series.
       The last row of each strength launches. In the paired sequence,
       only the last contact can finish the fight. */
    for (int i = 1; i < YN_YANG_ROWS; i++) {
        const uint8_t* cv = c->s->hit + c->partner_data + i * 32;
        uint8_t* out = c->att[YN_AT_YANG + i];
        int last = i == 5 || i == 15 || i == 18 || i == 11;
        /* The grounded partner hits once, then repeats two low-power kicks
           before the final blow. The aerial route already pays off per hit. */
        int pct = i <= 5 ? 280 : i >= 12 ? 255 : 200;
        impact(out, (cv[8] & 127) * pct / 100, last, 0x20 | (i == 1 ? 2 : 0), 2, i <= 5 || i >= 13,
               last ? 8 : 4, last ? 28 : 25, last ? 10 : 0);
        out[4] = 0;  /* Same rule for Yang, including his simultaneous hits. */
        if (cv[8] & 0x80) out[18] |= 0x20;
        if (!(cv[8] & 127)) out[0] = 0;
        if (!last) {
            out[1] = 19;
            out[6] = 8;
            out[7] = 0;
        }
    }
    tag_attack(c->att[YN_AT_TAG]);
    impact(c->att[YN_AT_SNAP], 10, 12, 0x10, 3, 0, 10, 25, 12);
    impact(c->att[YN_AT_AIR], 30, 1, 8, 3, 1, 8, 21, 10);
}

static int yun_attack_id(Ctx* c, uint32_t base, unsigned row) {
    int partner = base != c->hit_data;
    if (row >= (partner ? YN_YANG_ROWS : YN_BODY_ROWS))
        return fail(c, "invalid PL2C attack %u", row);
    return (int)row + (partner ? YN_AT_YANG : YN_AT_BODY);
}
