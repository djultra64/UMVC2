#ifndef STAGE_MODS_H
#define STAGE_MODS_H

/* A separate, one-based choice keeps every disc table indexed by a real stage.
   Training has no extra animated objects and no fog. Zero means the disc. */
#define STAGE_MOD_BASE 11
#define STAGE_MOD_LIMIT 110  /* signed byte cursor, 18 original menu entries */
extern int stage_mod_id;

void host_stage_scan(const char *root);
int host_stage_count(void);
/* What a random draw may land on: every stage but the Capcom vs. SNK 2 training one, which is only picked by hand.
   host_stage_draw(n) is the id of the n-th of them, from 0. */
int host_stage_draw_count(void);
int host_stage_draw(int n);
/* The stages of a Capcom vs. SNK 2 disc: a kind is that game's stage index and one (stage_mods.c's table). */
#define STAGE_KIND_AOMORI 1
#define STAGE_AOMORI_BARREL_OFFSET 340.0f  /* keep both barrel stacks and their shadows together */
#define STAGE_KIND_SHANGHAI 2
#define STAGE_SHANGHAI_WIDE 2.4f    /* how much larger than the disc's that stage is built (src/stg_shanghai.c) */
#define STAGE_KIND_FIRE 10
#define STAGE_KIND_CVS2_TRAINING 11
#define STAGE_KIND_NAIROBI 3
#define STAGE_KIND_LONDON 5
#define STAGE_KIND_KINDERDIJK 4
#define STAGE_KIND_BARENTSBURG 6
#define STAGE_KIND_NEW_YORK 7
#define STAGE_KIND_OSAKA 8
#define STAGE_KIND_OSAKA_STORM 9
int host_stage_find(int kind);      /* the id of the first stage of that kind of disc stage, 0 if none */
int host_stage_mod_kind(int id);    /* the kind of the stage of that id, 0 for none or a folder's pack */
const char *host_stage_mod_name(int id);    /* a stage's name in capitals, NULL for none */
void *host_stage_preview(int id);
int host_stage_load(int id, void *models, void *textures);
/* The kind of the chosen stage, loaded, when it is an animated stage of a disc image (its objects are src/stg_*.c), else 0;
   its model file, of host_stage_model_count() models, is in host memory, at host_stage_models(), not in the game's stage area */
int host_stage_kind(void);
/* A fixed world-space layout. Use one anchor per moving assembly and the same
   units for x, span and extra. Pass a vertex x only for continuous surfaces. */
float host_stage_layout_x(float x, float span, float extra);
static inline float stage_layout_x(float x, float span, float extra) {
    return host_stage_layout_x(x, span, extra);
}
/* The static model and its moving parts share these world-space anchors. */
#define STAGE_BAR_DOCK_Z (-850.0f)
#define STAGE_SHA_PROP_SCALE 0.72f
#define STAGE_ROOF_VALLEY 965.0f    /* where the storm's roof meets its copy (stage_fill_osakastorm.c) */
#define STAGE_KIN_SPAN 1260.0f
#define STAGE_KIN_EXTRA 300.0f
/* The distant towers and their rotating sails scale about the same base. */
#define STAGE_KIN_FAR_SCALE 2.0f
#define STAGE_KIN_FAR_X (-700.0f)
#define STAGE_KIN_FAR_Y (-34.0f)
#define STAGE_KIN_FAR_Z (-4250.0f)
#define STAGE_KIN_MILL_SHIFT 3600.0f  /* offset from the far tower, shared with its animated sails */
#define STAGE_NYC_SPAN 850.0f
#define STAGE_NYC_EXTRA 785.0f
#define STAGE_NAI_JEEP_SHIFT (-820.0f)  /* keep the missing nose and front wheel past the left edge */
void *host_stage_models(void);
int host_stage_model_count(void);
void host_stage_audio(int kind);          /* the sound pack of that kind of disc stage (stage_audio.h); 0 lets it go */
void host_stage_warn(const char *what);   /* a line in the log from the game side */
int host_stage_osaka_look(void);          /* the Osaka arena's look for this stage set: 0, 1 in turns (stage_fill_osaka.c) */
float host_stage_spread(void);            /* MVC2_AOM_SPREAD in a MVC2_STAGE_DEBUG build, else 1: how far apart the Aomori floats stand */
/* London's look (0 dusk, 1 night) as its code chose it, kept for the sky the port draws (game/stage_fill_london.c); what it
   returns is the look to use (MVC2_LONDON_LOOK in a MVC2_STAGE_DEBUG build, else what was chosen) */
int host_stage_london_look(int chosen);
/* each stage's objects, fog and light (src/stg_*.c) */
void stage_aomori_set(void);
void stage_shanghai_set(void);
void stage_fire_set(void);
void stage_cvs2training_set(void);
void stage_nairobi_set(void);
void stage_london_set(void);
void stage_kinderdijk_set(void);
void stage_barentsburg_set(void);
void stage_newyork_set(void);
void stage_osaka_set(void);
void stage_osakastorm_set(void);

/* The stages whose own land takes longer than a frame to make (a tenth of a second) have it made ahead, once in a run:
   file is the stage's model file, its pointers native (stage_mods.c). What is made depends on nothing else. */
void kinderdijk_prepare(const unsigned* file);
void nairobi_prepare(const unsigned* file);

#endif
