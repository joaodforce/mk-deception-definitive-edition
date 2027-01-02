#ifndef MKD_NATIVE_H
#define MKD_NATIVE_H
/* Shared by the native (Mac/Windows) layer. No game headers here. */

enum { ROUNDED = 255 };
typedef struct NativeVertex {
    float pos[3];
    float normal[3];
    float uv[2], uv2[2];
    unsigned char color[4];
    unsigned char bone[4];      /* the last is ROUNDED for the points that smooth.c adds: uv2 and the third weight hold something else then */
    float weight[3];
} NativeVertex;

typedef struct NativeSubMesh {
    unsigned int first_index, index_count;
    int material;               /* index in the geometry's material list */
} NativeSubMesh;

typedef struct NativeMesh {
    NativeVertex* vertices;
    unsigned int vertex_count;
    unsigned int* indices;
    unsigned int index_count;
    NativeSubMesh* subs;
    int sub_count;
    int wounds;                /* the parts from here on are flesh where a limb came off, which only shows then; 0: not known to have any */
    int from_gamecube;          /* some numbers mean different things by the kind of model, which assets.c learns last */
    int halved;                 /* GameCube: 1 its painted colours are at half the PS2's strength, 2 its opacity too */
    void* gpu;                  /* owned by the renderer */
    int plain, moved;           /* made from the engine's own lists, so it can go from one shape to another (pose_mesh); the renderer has not seen the last change yet */
    int shape[2]; float between;
    NativeVertex* rest;         /* what its bones move, when that is done here (pose_painted) */
    struct NativeMesh* smooth;  /* the same with rounder shapes, see smooth.c */
    float middle[3], size;      /* a ball around it, once somebody asked; 0 before */
    unsigned long long parts;   /* and there: which parts it has */
} NativeMesh;

NativeMesh* native_smooth_mesh(NativeMesh* mesh, unsigned long long seen);
void renderer_let_go(const NativeMesh* mesh);        /* it is about to be freed */
void native_smooth_free(NativeMesh* mesh);

/* PS2 mesh decoder (ps2mesh.c). Returns 0 when the data is not understood. */
/* bones/bone_count: the material's own bone table; the packets index into it. */
int ps2_decode_mesh(NativeMesh* mesh, int material, const int* bones, int bone_count, const unsigned char* data, unsigned int size);

/* PS2 texture decoder (ps2texture.c): fills RGBA8, alpha 0x80 becomes 255. */
unsigned char* ps2_decode_texture(const unsigned char* data, unsigned int size, int width, int height, int depth);

/* The same for the GameCube's files (gcmesh.c, gctexture.c). */
int gc_decode_mesh(NativeMesh* mesh, const unsigned char* head, unsigned head_size, const unsigned char* data, unsigned data_size, const int* materials, int lists,
                   unsigned int** places);
unsigned char* gc_decode_texture(const unsigned char* data, unsigned int size, int width, int height, int kind, const unsigned char* palette, int palette_kind);
extern const unsigned char* native_file_start;      /* the GameCube's drawing data begins at multiples of 32 from here */

#endif
