/* A row in the host must remain below 128. Allocate both variants at the
   same index, comparing the pair before deduplication. A new contact is
   identified by atck_type in the corresponding PL08 bank. */
static int vega_power(Ctx* c, int bare, int row) {
    size_t base = bare ? c->vega->hit_data : c->hit_data;
    return c->s->hit[base + row * 32 + 8] & 0x7f;
}

static void vega_fixed(Ctx* c) {
    static const int throws[] = {95, 139, 47, 64, 92, 57, 58, 59, 60, 61, 62, 96, 98};
    for (int bare = 0; bare < 2; bare++) {
        uint8_t (*att)[ATT_SIZE] = bare ? c->vega->att : c->att;
        size_t bank = bare ? c->vega->hit_data : c->hit_data;
        for (size_t i = 0; i < sizeof throws / sizeof *throws; ++i) {
            int id = (i < 3 ? VG_AT_THROW_P : VG_AT_AIR_K - 3) + (int)i;
            int pow = vega_power(c, bare, throws[i]);
            int scale = id < VG_AT_IZUNA ? 195 : id == VG_AT_IZUNA ? 170 : id < VG_AT_BLOODY ? 90 : 84;
            impact(att[id], pow * scale / 100, 1, i < 4 ? 8 : i == 4 ? 0x10 : 0x20,
                   3, i == 1 || i == 3, 8, i < 2 ? 27 : 21, 10);
            vega_hit(att[id], c->s->hit + bank + throws[i] * 32, bare);
        }
        tag_attack(att[VG_AT_TAG]);
        impact(att[VG_AT_SNAP], 10, 12, 0x10, 3, 0, 10, 25, 12);
        impact(att[VG_AT_FORWARD_MK], vega_power(c, bare, 7), 0, 2, 2, 1, 9, 25, 4);
        impact(att[VG_AT_FORWARD_HK], vega_power(c, bare, 22), 1, 2, 3, 1, 10, 28, 6);
        impact(att[VG_AT_JUMP_LK], vega_power(c, bare, 19), 0, 2, 1, 1, 6, 25, 3);
        /* Scarlet Mirage leaves the ground on its last series. The first kicks
           take the rival up with Vega, whose speed the engine adds, and the
           last one knocks him down with neither recovery nor roll. */
        impact(att[VG_AT_MIRAGE_LIFT], vega_power(c, bare, 89) * 50 / 100, 2, 0x20, 2, 1, 5, 26, 0);
        impact(att[VG_AT_MIRAGE_END], vega_power(c, bare, 91) * 230 / 100, 21, 0x20, 3, 1, 8, 28, 10);
        vega_hit(att[VG_AT_MIRAGE_LIFT], c->s->hit + bank + 89 * 32, bare);
        vega_hit(att[VG_AT_MIRAGE_END], c->s->hit + bank + 91 * 32, bare);
        /* The air Izuna Drop: the Izuna Drop's row as a hyper, as strong as the
           air punch throw. The rival can neither recover nor roll, and stays
           down long enough for Vega to get up first. */
        impact(att[VG_AT_DROP], vega_power(c, bare, 92) * 185 / 100, 21, 0x20, 3, 0, 8, 21, 10);
        att[VG_AT_DROP][7] = 24;
        vega_hit(att[VG_AT_DROP], c->s->hit + bank + 92 * 32, bare);
    }
}

static int vega_attack_id(Ctx* c, unsigned row, int early) {
    if (!row || row >= VG_HIT_ROWS) return fail(c, "invalid PL08 attack %u", row);
    if (row == 96) return VG_AT_BLOODY;
    if (row == 98) return VG_AT_BLOODY_END;
    /* The airborne series of Scarlet Mirage by strength: 75-76, 80-82, 89-91. */
    if (row == 76 || row == 82 || row == 91) return VG_AT_MIRAGE_END;
    if (row == 75 || row == 80 || row == 81 || row == 89 || row == 90) return VG_AT_MIRAGE_LIFT;
    uint8_t pair[2][ATT_SIZE];
    int hyper = (row >= 48 && row <= 56) || (row >= 72 && row <= 91) || (row >= 111 && row <= 137);
    int kick = (row >= 66 && row <= 91) || row == 142 || row == 143;
    int roll = (row >= 24 && row <= 35) || (row >= 99 && row <= 101);
    int high = (row >= 36 && row <= 42) || (row >= 48 && row <= 56);
    int launch = !early && (kick || hyper || row == 43);
    /* All nine kicks of Scarlet Mirage now connect. Keep its total, with the
       weight on the last one. */
    int mirage = row >= 72 && row <= 91;
    /* The tip and base of the final rolling slash form a single swing. */
    if (row >= 99 && row <= 101) early = 0;
    for (int bare = 0; bare < 2; bare++) {
        size_t bank = bare ? c->vega->hit_data : c->hit_data;
        const uint8_t* cv = c->s->hit + bank + row * 32;
        int power = (cv[8] & 0x7f) * (mirage ? 85 : hyper ? 128 : roll ? 120 : 122) / 100;
        int stop = (int8_t)cv[16];
        if (early) stop = roll ? 4 : 5;
        else if (stop < 4 || stop > 16) stop = 10;
        impact(pair[bare], power, launch ? 1 : 0, (hyper ? 0x20 : 0x10) | (high ? 2 : row == 43 ? 4 : 0),
               early ? 2 : 3, kick, stop, launch ? 28 : 25, early ? 0 : launch ? 9 : 5);
        vega_hit(pair[bare], cv, bare);
        if (early) {
            pair[bare][6] = 22;
            pair[bare][7] = 0;
        }
    }
    for (int id = VG_AT_DYNAMIC; id < ATT_ROWS; id++) {
        if (!c->att_mine[id]) {
            memcpy(c->att[id], pair[0], ATT_SIZE);
            memcpy(c->vega->att[id], pair[1], ATT_SIZE);
            c->att_mine[id] = 1;
            return id;
        }
        if (!memcmp(c->att[id], pair[0], ATT_SIZE) && !memcmp(c->vega->att[id], pair[1], ATT_SIZE)) return id;
    }
    return fail(c, "out of PL08 attack rows");
}
