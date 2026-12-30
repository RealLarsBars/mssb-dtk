#include "game/mods/ghost_furniture.h"
#include "C3/geoPalette.h"
#include "C3/geoPalette/DisplayObject.h"
#include "Dolphin/OS/OSCache.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "HugeAnimStruct.h"
#include "game/mods/park_show.h"
#include "main/graphics/camera_projection.h"
#include "main/model/model.h"

#define PIECES_MOST 8
#define PARTS_MOST 3

typedef struct _GhostModel {
    ActorBone* bone;
    struct DODisplayObj* object;
} GhostModel;

typedef struct _GhostPiece {
    GhostModel parts[PARTS_MOST];
    Vec place;
    u8 partCount;
    u8 opacity; // that it is drawn with
} GhostPiece;

static GhostPiece ghosts[PIECES_MOST];
static GhostModel eyes;
static u8 ghostCount;

// This has to be looked up when the park is loaded: on the way back to the menus, the game forgets the file while it still draws it.
static BOOL findModel(const char* name, GhostModel* out) {
    u8* file = (u8*)hugeAnimStruct.stadiumFileHeader;
    ActorLayoutFile* layout = (ActorLayoutFile*)(file + *(u32*)file);
    DODisplayDataPtr models = (DODisplayDataPtr)layout->header.geoPaletteName;

    out->bone = parkShow_findBone(name, 0);
    if (out->bone == NULL) {
        return FALSE;
    }
    out->object = (struct DODisplayObj*)models->descriptorArray[out->bone->geoFileID].layout;
    return TRUE;
}

void ghostFurniture_clear(void) {
    ghostCount = 0;
    eyes.bone = NULL;
}

void ghostFurniture_addPart(int piece, const char* name) {
    GhostPiece* ghost = &ghosts[piece];

    if (ghost->partCount < PARTS_MOST && findModel(name, &ghost->parts[ghost->partCount])) {
        ghost->partCount++;
    }
}

void ghostFurniture_setEyes(const char* name) {
    findModel(name, &eyes);
}

void ghostFurniture_load(const char* const* names, int count) {
    int i;

    ghostFurniture_clear();
    for (i = 0; i < count && i < PIECES_MOST; i++) {
        ghosts[i].partCount = 0;
        ghosts[i].opacity = 0;
        ghostFurniture_addPart(i, names[i]);
    }
    ghostCount = i;
}

// All colors of a model have the same opacity.
static void setOpacity(const GhostModel* model, u8 opacity) {
    ColorData* colors = model->object->colorData;
    u8* color = (u8*)colors->colorArray;
    int i;

    for (i = 0; i < colors->numColors; i++) {
        color[4 * i + 3] = opacity;
    }
    DCStoreRange(color, 4 * colors->numColors);
}

void ghostFurniture_show(int piece, const Vec* place, f32 opacity) {
    GhostPiece* ghost = &ghosts[piece];
    u8 value = 255.0f * opacity;
    int i;

    if (piece >= ghostCount) {
        return;
    }
    ghost->place = *place;
    if (value != ghost->opacity) {
        ghost->opacity = value;
        for (i = 0; i < ghost->partCount && value != 0; i++) {
            setOpacity(&ghost->parts[i], value);
        }
    }
}

BOOL ghostFurniture_has(const ActorBone* bone) {
    int i, k;

    for (i = 0; i < ghostCount; i++) {
        for (k = 0; k < ghosts[i].partCount; k++) {
            if (ghosts[i].parts[k].bone == bone) {
                return TRUE;
            }
        }
    }
    return ghostCount != 0 && bone == eyes.bone;
}

static void drawModel(const GhostModel* model, Mtx view) {
    CTRLBuildMatrix(model->bone->orientationCtrl, model->object->worldMatrix);
    DOVARender(model->object, view, 0, 0);
}

static void drawGhosts(Mtx view, int flag, u32 pass) {
    f32 depths[PIECES_MOST];
    u8 order[PIECES_MOST];
    int count = 0;
    int i, k;

    if (flag == 0 || ghostCount == 0) {
        return; // the players are not drawn yet
    }
    // The furthest one first.
    for (i = 0; i < ghostCount; i++) {
        const Vec* place = &ghosts[i].place;
        f32 depth = view[2][0] * place->x - view[2][1] * place->y + view[2][2] * place->z;

        if (ghosts[i].opacity == 0) {
            continue;
        }
        for (k = count++; k > 0 && depths[k - 1] > depth; k--) {
            depths[k] = depths[k - 1];
            order[k] = order[k - 1];
        }
        depths[k] = depth;
        order[k] = i;
    }
    GXSetProjection(getCameraByMode(getCurrentDrawView())->proj, GX_PERSPECTIVE);
    GXInvalidateVtxCache();
    GXSetCullMode(GX_CULL_BACK);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    for (i = 0; i < count; i++) {
        const GhostPiece* ghost = &ghosts[order[i]];

        // First only how far away it is, so that its other sides don't show through its front.
        GXSetColorUpdate(GX_FALSE);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
        for (k = 0; k < ghost->partCount; k++) {
            drawModel(&ghost->parts[k], view);
        }
        GXSetColorUpdate(GX_TRUE);
        GXSetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
        for (k = 0; k < ghost->partCount; k++) {
            drawModel(&ghost->parts[k], view);
        }
    }
    if (eyes.bone != NULL) {
        drawModel(&eyes, view);
    }
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}

void ghostFurniture_queue(void) {
    if (ghostCount != 0) {
        setStadiumDrawHook(drawGhosts); // the park has no objects of the game that would need it
    }
}
