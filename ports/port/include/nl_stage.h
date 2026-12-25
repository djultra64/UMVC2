/*
 * nl_stage.h  The model draws of a fight's stage in 16:9 (nl/nl_obj.c), for the stage files in game/ (stage_fill.h)
 *
 * Drawing only: none of these writes the game's models or its state. The coordinates are the model's own, as its
 * vertex records hold them (the game's stage units); a matrix is row-vector, translation in the last row.
 */
#ifndef NL_STAGE_H
#define NL_STAGE_H

#include <stdint.h>

/* a vertex of a group copy or of a made mesh: x y z, texture coordinates, colour ARGB (vertex-colour groups only) */
typedef struct {
    float x, y, z, u, v;
    uint32_t argb;
} NL_PV;

/* A group copy's vertex function: i counts the vertices of the copy in its primitives' order (back references written
   out, so a vertex the model shares comes once for each use, to be treated the same: make the function a function of
   pos/uv/argb alone); it may change them all. argb counts only for a group whose vertices carry a colour (its lighting
   byte is -3, as the clock tower's); in other groups it is read and not used. */
typedef void (*NL_VTXFN)(int i, float pos[3], float uv[2], uint32_t* argb, void* user);

/* uv modes of nlObjPutMesh: the texture's TSP bits (1 clamp v, 2 clamp u, 4 mirror v, 8 mirror u), or the group's own */
#define NL_UV_GROUP (-1)
#define NL_UV_REPEAT 0
#define NL_UV_CLAMP 3
#define NL_UV_MIRROR 12

/* or-ed into uvmode of nlObjPutMesh: the mesh takes its colour and alpha from the vertices, also from a group that is flat or lit */
#define NL_MESH_VTXCOL 16
/* A flat surface in a lit group. Use the first triangle's winding for its normal, in model space. */
#define NL_MESH_PLANAR 32
/* Blend a textured overlay by vertex alpha, testing depth without writing it. Implies NL_MESH_VTXCOL. */
#define NL_MESH_ALPHA 64

#define NL_MESH_VTX 256     /* a made mesh's most vertices, and triangles */
#define NL_MESH_TRI 512

/* The next draw of the stage's model obj (call from the stage file's `before`, which is called ahead of the model) leaves
   group grp out. Only that draw: the call is made every frame. */
void nlObjHideGroup(int* obj, int grp);

/* The next draw of obj draws, instead of group grp and at its place in the order (its list, depth and translucency are
   the model's own, the game's culling too), a copy of the group whose vertices fn may change. Room for 4096 vertices and
   1024 primitives; a larger group is drawn as it is. fn NULL: as nlObjHideGroup. */
void nlObjReplaceGroup(int* obj, int grp, NL_VTXFN fn, void* user);

/* The same copy drawn in addition, now (from the stage file's `draw`, after the model; for a model drawn in several
   places in a frame call it once for the place wanted), through m (NULL: as it is), from both sides, in real depth, over
   the whole canvas. To make the model's group disappear too, hide it. */
void nlObjPutGroupFn(int* obj, int grp, const float m[16], NL_VTXFN fn, void* user);

/* The group grp of obj drawn once more through m (nlObjPutGroup's, in nl_obj.c). */
void nlObjPutGroup(int* obj, int grp, const float m[16]);

/* A mesh made at run time, in the material (texture, translucency, punch-through, lighting) of group grp of obj: nv
   vertices (at most NL_MESH_VTX) and, if tri is not NULL, ntri triangles (at most NL_MESH_TRI) of indexes into them, three
   each; with tri NULL the vertices make one triangle strip. uvmode: NL_UV_*. m: as nlObjPutGroupFn's. Drawn from both sides,
   in real depth, over the whole canvas. The vertex colours count if the group's do (lighting byte -3, else its own lighting
   is by the group's colour and the mesh is lit by ambience alone unless NL_MESH_PLANAR is set). */
void nlObjPutMesh(int* obj, int grp, const NL_PV* v, int nv, const uint16_t* tri, int ntri, int uvmode, const float m[16]);

/* A strip of n (3 to NL_MESH_VTX) vertices of x y z u v, the colour each takes, in the material of group grp: nlObjPutMesh
   with the group's own uv mode and no matrix. */
void nlObjPutStrip(int* obj, int grp, const float (*v)[5], const uint32_t* argb, int n);

/* The rest of nl_obj.c's stage draws (rows of stage_fill.h: SIDE_ROW) */
void nlObjPutSide(int* obj, int side, float minw, float inset, int mode, float zf, int grp);
void nlObjPutSideReset(void);

#endif
