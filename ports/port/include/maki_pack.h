#ifndef MAKI_PACK_H
#define MAKI_PACK_H

/* Layout of the image built from PL24. maki_moves.h includes this file.
   The first 18 attacks use Marvel's normal numbering. Every PL24 attack row
   keeps its source index after MK_AT_BODY. Row zero is empty in the source,
   its slot holds the snapback. */
enum {
    MK_AT_LAUNCH = 8, MK_AT_BODY = 18, MK_BODY_ROWS = 103,
    MK_AT_SNAP = MK_AT_BODY,
    MK_AT_THROW_P = MK_AT_BODY + 39, MK_AT_THROW_K = MK_AT_BODY + 68,
    MK_AT_AIR = MK_AT_BODY + MK_BODY_ROWS, MK_AT_TAG, MK_AT_ASSIST_SLIDE
};

/* Group 21 keeps PL24's 68 own moves and group 22 its 31 effects. Group 23
   is the source's single shot entry, a placeholder that no move uses. */
enum { MK_OWN_COUNT = 68, MK_EFFECT_COUNT = 31, MK_SHOT_COUNT = 1, MK_GRIPS = 56 };

/* Group 25: entries 0..33 are PL24's normals, then the extra poses. The four
   grab variants differ from O4 and O38 only in the reach of the throw box.
   The tag's second kick (A22) and second gesture (N45) take turns with
   Char_Extra 8 (A23) and Char_Change 0 (N44). */
enum {
    MK_NORMAL = 25, MK_NORMAL_COUNT = 34,
    MK_ELBOW = 30, MK_CHAIN_MP, MK_CHAIN_HP, MK_CHAIN_HK,
    MK_SNAP_POSE, MK_DODGE_P, MK_DODGE_K, MK_CHAIN_MISS,
    MK_TENGU_M, MK_TENGU_H, MK_AIR_RAKUYO_2, MK_AIR_RAKUYO_3,
    MK_TAG_KICK, MK_TAG_OUT,
    MK_POSES
};

/* The native cast leaves in 26 ticks of gesture, and its jump-in kick stays
   out for 26 ticks, until it lands. */
enum { MK_TAG_TICKS = 26 };

/* cg_flag1 names the light that PL24 draws with this frame: an animation of
   group 22, or 0 for none. It is always added to the picture behind it, and
   runs on its own timers while the number stays the same. The high bit puts
   it behind her, otherwise it is in front (see shl36_ef.c's prio_level). */
enum { MK_LIGHT_MASK = 0x7f, MK_LIGHT_BEHIND = 0x80 };
static inline int maki_light(unsigned flag) { return (int)(flag & MK_LIGHT_MASK); }
static inline int maki_light_behind(unsigned flag) { return (flag & MK_LIGHT_BEHIND) != 0; }
/* PL24 has empty slots in group 22. Pictures 28..30 are independent
   animations. Only the back half of Tesshin's arc uses the rear layer. */
static inline int maki_light_valid(unsigned flag) {
    if (maki_light_behind(flag)) return maki_light(flag) >= 14 && maki_light(flag) <= 20;
    return flag <= 1 || (flag >= 11 && flag <= 13) || (flag >= 21 && flag <= 27);
}

/* cg_rival: the source attack row in the high byte, the grip in the low one. */
static inline int maki_row(unsigned rival) { return (int)(rival >> 8 & 0xff); }
static inline int maki_grip(unsigned rival) { return (int)(rival & 0xff); }

/* A grip names the held body's pose in PL24's caught strip. Marvel's group 16
   keeps most of them in the same place. PL24's 8 (upside down on the head) is
   Marvel's 19, its 9 (tipped back in the air) Marvel's 11, and its 25 (seated
   in the air) is nearest to 14, falling on the back. */
static inline int maki_caught_pose(int no) {
    if (no == 8) return 19;
    if (no == 9) return 11;
    if (no == 25) return 14;
    return no <= 20 ? no : 13 + no % 5;
}

/* PL24 numbers the contacts of a multiple hit. HIT_DATA has a spare byte at
   0x1a, where the converter leaves that number: a new one is a new hit. */
enum { MK_CONTACT_BYTE = 0x1a };

#endif
