// Most shapes of a picture belong to the stadium and the players, and the game sets them up in the same way each time: only
// where they are, the light on them and the places of their corners differ. So the words for the chip are kept for each object,
// and the next time only what differs is written over.
#include "C3/geoPalette.h"
#include "C3/geoPalette/DisplayObject.h"
#include "main/graphics/shadow_map.h"
#include "Dolphin/gx.h"
#include "mesh.h"

void SetState(DisplayStateList* state, struct DODisplayObj* object, MtxPtr camera);

#define RECORDS 384
#define PARTS 0x10000
enum { LOOKS = 9, MAX_PATCHES = 512, MAX_MESHES = 1024, MAX_TEXTURES = 256 };
typedef struct Record {
    struct Record* next;
    const struct DODisplayObj* object;
    u32 looks[LOOKS];                // what it depends on besides the object
    u32 inherited, constants[8][2];  // those of the stages' fixed colors that the object leaves as they were
    u32 oldPictures, pictures[8];    // the same for pictures
    u32 *words, count, room;         // room: how much there is
    u32 *parts, partRoom;            // the lists below are in there
    Patch* patches;
    Mesh** meshes;
    Texture** textures;
    const u32** heads;               // the game's descriptions of the textures
    u32* settings;                   // what the object leaves in the graphics chip's registers, for those after it
    u32 patchCount, meshCount, textureCount, headCount, settingCount;
    u32 headSum, versions;
    u32 draws, triangles, used;
} Record;

static Record records[RECORDS];
static Record* table[256];
static u32 recordCount, partsUsed;
static u32 partSpace[PARTS];
static BOOL isNoRoom; // all start anew with the next picture, as the chip still needs the words of this one

// ---- The one that is being made
Recording recording;
static Record draft;
static Patch patches[MAX_PATCHES];
static Mesh* meshes[MAX_MESHES];
static Texture* textures[MAX_TEXTURES];
static const u32* heads[MAX_TEXTURES];
static u32* firstWord;
static u32 lostBefore, drawsBefore, trianglesBefore, unknownBefore;
static const DisplayStateList* states;

BOOL gfx_hasNoRoom(void) { return isNoRoom; }
void gfx_forgetObjects(void) {
    memset(table, 0, sizeof(table));
    recordCount = partsUsed = keptArena.used = 0;
    isNoRoom = FALSE;
    recording.isOn = FALSE;
}

void gfx_notePatch(u32 kind, f32 scale, u32 which, u32 coordinate, const f32* part) { // right before its words
    Patch* patch = &patches[draft.patchCount];

    if (draft.patchCount == MAX_PATCHES) {
        recording.isOn = FALSE;
        return;
    }
    draft.patchCount++;
    patch->kind = kind, patch->at = gfxWords - firstWord, patch->scale = scale, patch->which = which;
    patch->state = recording.state;
    if (kind == PATCH_COORDINATE) {
        patch->part[0] = part[0], patch->part[1] = part[1];
        patch->setup = xfReg[0x1040 + coordinate], patch->post = xfReg[0x1050 + coordinate];
        patch->matrix = coordinate < 4 ? xfReg[0x1018] >> (6 + 6 * coordinate) & 63 : xfReg[0x1019] >> (6 * (coordinate - 4)) & 63;
    }
}
void gfx_noteMesh(Mesh* mesh) {
    if (draft.meshCount == MAX_MESHES) recording.isOn = FALSE;
    else meshes[draft.meshCount++] = mesh;
}
void gfx_noteTexture(Texture* tex) {
    u32 i;

    for (i = 0; i < draft.textureCount; i++) {
        if (textures[i] == tex) return;
    }
    if (draft.textureCount == MAX_TEXTURES) recording.isOn = FALSE;
    else textures[draft.textureCount++] = tex;
}

static u32 headsSum(const u32** list, u32 count) {
    u32 sum = 0, i;

    for (i = 0; i < count; i++) {
        const u32* head = list[i];
        sum = (sum << 7 | sum >> 25) + head[0] + head[1] * 3 + head[2] * 5 + head[3] * 7 + head[4] * 9 + head[5] * 11 + head[6] * 13;
    }
    return sum;
}

// What the words depend on: the object's description, and what was set up before it
static void look(const struct DODisplayObj* object, u32* looks) {
    u32 sum = checksum(object->displayData->displayStateList, object->displayData->numStateEntries * sizeof(DisplayStateList));

    sum += checksum(object, 0x18);
    sum = sum * 31 + checksum(object->positionData, sizeof(*object->positionData));
    if (object->colorData != NULL) sum = sum * 31 + checksum(object->colorData, sizeof(*object->colorData));
    if (object->textureData != NULL) sum = sum * 31 + checksum(object->textureData, object->numTextureChannels * sizeof(TextureData));
    if (object->lightingData != NULL) sum = sum * 31 + checksum(object->lightingData, sizeof(*object->lightingData));
    looks[0] = sum;
    looks[1] = bpReg[0x40], looks[2] = bpReg[0x41], looks[3] = bpReg[0xF3];
    looks[4] = (bpReg[0] & 0xC000) | (bpReg[0xF6] & 15) << 16 | (bpReg[0xF7] & 15) << 20 | (bpReg[0xF8] & 15) << 24 | (bpReg[0xF9] & 15) << 28;
    looks[5] = xfReg[0x100E];
    looks[6] = (bpReg[0xFA] & 15) | (bpReg[0xFB] & 15) << 4 | (bpReg[0xFC] & 15) << 8 | (bpReg[0xFD] & 15) << 12 | (sphereMapEnabled != 0) << 16
             | (highlightLight != NULL) << 17 | (overrideHighlightSize != NULL) << 18 | isShadowMapEnabled() << 20;
    looks[7] = object->shadowTexObj != NULL && isShadowMapEnabled() ? getShadowState()->drawFlags : 0;
    looks[8] = xfReg[0x1012];
}

static BOOL areConstantsSame(const Record* record) {
    u32 i;

    for (i = 0; i < 8; i++) {
        const u32* now = i < 4 ? tevConstant[i] : tevColor[i - 4];
        if ((record->inherited >> i & 1) && (now[0] != record->constants[i][0] || now[1] != record->constants[i][1])) return FALSE;
    }
    for (i = 0; i < 8; i++) {
        if ((record->oldPictures >> i & 1) && pictureRegisters(i) != record->pictures[i]) return FALSE;
    }
    return TRUE;
}

// Those that the object set and that another one may go by: the pictures, the stages and how they are put together
static BOOL isSetting(u32 at) {
    return (recording.written[at >> 5] >> (at & 31) & 1) && (at < 0x10 || (at >= 0x28 && at < 0x30) || (at >= 0x40 && at < 0x44) || at >= 0x80) && at != 0xFE && !(at >= 0xE0 && at < 0xE8);
}

static void leaveSettings(const Record* record) {
    u32 i;

    for (i = 0; i < record->settingCount; i++) {
        u32 value = record->settings[i];

        if (value >> 24 == 0xFF) tlutAddress[value & 1023] = record->settings[++i]; // the place of a picture's colors
        else if (value >> 24 >= 0xE0 && value >> 24 < 0xE8) (value & 0x800000 ? tevConstant : tevColor)[(value >> 24) - 0xE0 >> 1][value >> 24 & 1] = value;
        else bpReg[value >> 24] = value;
    }
}

// Brings what the words point to up to date. FALSE: they have to be made again
static BOOL refresh(Record* record) {
    u32 i, versions = 0;
    BOOL isSame = TRUE;

    for (i = 0; i < record->textureCount; i++) {
        refreshTexture(record->textures[i]);
        versions += record->textures[i]->version;
    }
    if (versions != record->versions) return FALSE;
    for (i = 0; i < record->meshCount; i++) {
        if (!refreshMesh(record->meshes[i])) isSame = FALSE;
    }
    return isSame;
}

static void replay(const Record* record, struct DODisplayObj* object, MtxPtr camera) {
    u32 *start = gfxWords, *next = gfxWords, i, last = ~0;
    BOOL isCopy = !canJump || isForShadows || record->used == pictureNumber; // twice in a picture: the first one's are in use

    if (isCopy) memcpy(start, record->words, record->count * 4);
    else start = record->words;
    for (i = 0; i < record->patchCount; i++) {
        const Patch* patch = &record->patches[i];

        if (patch->kind == PATCH_COORDINATE && patch->state != last) { // the game works out where things shine
            last = patch->state;
            SetState(&object->displayData->displayStateList[last], object, camera);
        }
        gfxWords = start + patch->at;
        gfx_writePatch(patch);
    }
    gfxWords = isCopy ? start + record->count : next;
    if (!isCopy) gfx_goThrough(start, record->count);
    gfxCounts.draws += record->draws, gfxCounts.triangles += record->triangles;
    gfxCounts.kept++;
    leaveSettings(record);
    gfx_startOver();
}

// Before the object's shapes. TRUE: they are drawn already
BOOL gfx_drawKept(struct DODisplayObj* object, MtxPtr camera) {
    u32 looks[LOOKS], i, hash = (u32)object >> 5 ^ (u32)object >> 13, chain = 0;
    Record *record, *oldest = NULL;

    recording.isOn = FALSE;
    if (!gfx_isDrawing() || sTevSetupCallback != NULL || sTevStageCallback != NULL || object->sphereMapTexObj != NULL) return FALSE;
    gfx_flushVertices();
    if (gx->dirtyState) __GXSetDirtyState();
    gfx_endShapes();
    gfx_letChipBegin();
    look(object, looks);
    for (record = table[hash & 255]; record != NULL; record = record->next) {
        if (record->object != object) continue;
        for (i = 0; i < LOOKS && record->looks[i] == looks[i]; i++) {}
        if (i == LOOKS && areConstantsSame(record) && headsSum(record->heads, record->headCount) == record->headSum) break;
        chain++;
        if (oldest == NULL || record->used < oldest->used) oldest = record;
    }
    gfx_startObject();
    if (record != NULL && gfx_hasRoom(record->count + 400) && refresh(record)) {
        replay(record, object, camera);
        record->used = pictureNumber;
        return TRUE;
    }
    // From nothing, so that the words are right after anything
    gfx_startOver();
    if (record == NULL && chain >= 4) record = oldest;
    if (isNoRoom || (record != NULL && record->used == pictureNumber)) return FALSE; // its words are in use
    memset(&draft, 0, sizeof(draft));
    draft.object = object;
    memcpy(draft.looks, looks, sizeof(looks));
    recording.isOn = TRUE, recording.old = record, recording.state = 0, recording.constantsSet = recording.inherited = 0, recording.oldPictures = 0;
    memset(recording.written, 0, sizeof(recording.written));
    states = object->displayData->displayStateList;
    firstWord = gfxWords;
    lostBefore = gfxCounts.lost, drawsBefore = gfxCounts.draws, trianglesBefore = gfxCounts.triangles, unknownBefore = gfxCounts.unknown;
    return FALSE;
}

typedef struct TexturePlaces { u16 index; u16 unknown; u32 rest[7]; } TexturePlaces; // as DOTexGet in DisplayObject.c

// Before each of the object's states
void gfx_noteState(const struct DODisplayObj* object, u32 number) {
    const DisplayStateList* state = &states[number];
    u32 i;

    if (!recording.isOn) return;
    if (state->id == 4) { // a matrix for some of the corners
        recording.isOn = FALSE;
    } else if (state->id == 3) { // the first one like it
        for (i = 0; i < number; i++) {
            if (states[i].id == 3 && *(const u32*)&states[i] == *(const u32*)state && states[i].setting == state->setting) break;
        }
        recording.state = i;
    } else if (state->id == 1) {
        const TexturePlaces* places = (const TexturePlaces*)object->textureData[state->setting >> 13 & 7].texturePalette;
        const u32* head = (const u32*)((const u8*)&places[places[(state->setting & 0x1FFF) + 1].index] + 4);

        for (i = 0; i < draft.headCount && heads[i] != head; i++) {}
        if (i == MAX_TEXTURES) recording.isOn = FALSE;
        else if (i == draft.headCount) heads[draft.headCount++] = head;
    }
}

void gfx_keepObject(void) { // after its shapes
    Record *record = recording.old, *next;
    u32 count, parts, i, settings[512];

    if (!recording.isOn) return;
    gfx_endShapes();
    recording.isOn = FALSE;
    if (gfxCounts.lost != lostBefore || gfxCounts.unknown != unknownBefore || isFull || isMeshFull) return;
    draft.count = count = gfxWords - firstWord;
    for (i = 0; i < 0xFF; i++) {
        if (!isSetting(i)) continue;
        settings[draft.settingCount++] = (bpReg[i] & 0xFFFFFF) | i << 24;
        if ((i & 0xDC) == 0x98) {
            settings[draft.settingCount++] = 0xFF000000 | (bpReg[i] & 1023);
            settings[draft.settingCount++] = tlutAddress[bpReg[i] & 1023];
        }
    }
    for (i = 0; i < 8; i++) {
        if (!(recording.constantsSet >> i & 1)) continue;
        memcpy(&settings[draft.settingCount], i < 4 ? tevConstant[i] : tevColor[i - 4], 8), draft.settingCount += 2;
    }
    parts = (draft.patchCount * sizeof(Patch) + 3) / 4 + draft.meshCount + draft.textureCount + draft.headCount + draft.settingCount;
    if (record != NULL) {
        draft.words = record->words, draft.room = record->room, draft.parts = record->parts, draft.partRoom = record->partRoom;
    }
    if (count + KEPT_END > draft.room) {
        draft.room = (count + KEPT_END + 64) & ~3;
        draft.words = takeMemory(&keptArena, draft.room * 4, 16);
        if (draft.words == NULL) {
            isNoRoom = TRUE;
            return;
        }
    }
    if (parts > draft.partRoom) {
        draft.partRoom = parts + 16;
        if (partsUsed + draft.partRoom > PARTS) {
            isNoRoom = TRUE;
            return;
        }
        draft.parts = &partSpace[partsUsed], partsUsed += draft.partRoom;
    }
    if (record == NULL) {
        u32 hash = (u32)draft.object >> 5 ^ (u32)draft.object >> 13;

        if (recordCount == RECORDS) {
            isNoRoom = TRUE;
            return;
        }
        record = &records[recordCount++];
        record->next = table[hash & 255], table[hash & 255] = record;
    }
    memcpy(draft.words, firstWord, count * 4);
    draft.patches = (Patch*)draft.parts;
    draft.meshes = (Mesh**)(draft.patches + draft.patchCount);
    draft.textures = (Texture**)(draft.meshes + draft.meshCount);
    draft.heads = (const u32**)(draft.textures + draft.textureCount);
    draft.settings = (u32*)(draft.heads + draft.headCount);
    memcpy(draft.settings, settings, draft.settingCount * 4);
    memcpy(draft.patches, patches, draft.patchCount * sizeof(Patch));
    memcpy(draft.meshes, meshes, draft.meshCount * 4);
    memcpy(draft.textures, textures, draft.textureCount * 4);
    memcpy(draft.heads, heads, draft.headCount * 4);
    draft.headSum = headsSum(heads, draft.headCount);
    for (i = 0; i < draft.textureCount; i++) draft.versions += textures[i]->version;
    draft.inherited = recording.inherited, draft.oldPictures = recording.oldPictures;
    memcpy(draft.pictures, recording.pictures, sizeof(draft.pictures));
    for (i = 0; i < 8; i++) memcpy(draft.constants[i], recording.constants[i], 8);
    draft.draws = gfxCounts.draws - drawsBefore, draft.triangles = gfxCounts.triangles - trianglesBefore;
    draft.used = pictureNumber;
    next = record->next;
    *record = draft;
    record->next = next;
}

// A shape of a shadow: instead of the game's own, which sets up pictures and lists that a shadow doesn't use
void drawDisplayObjectFlat(struct DODisplayObj* object, MtxPtr camera, int flag) {
    const DisplayStateList* state = object->displayData->displayStateList;
    u32 i, places = (u32)object->positionData->positionArray & 0x3FFFFFFF;
    Mtx whole;

    if (!gfx_isDrawing()) return;
    PSMTXConcat(camera, object->worldMatrix, whole);
    GXLoadPosMtxImm(whole, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    gfx_flushVertices();
    if (gx->dirtyState) __GXSetDirtyState();
    for (i = object->displayData->numStateEntries; i != 0; i--, state++) {
        const u8 *list = state->primitiveList, *end = list + state->listSize;

        while (list != NULL && list < end) {
            const Mesh* mesh;

            while (list < end && *list < 0x80) { // the settings between the shapes
                list += *list == 0x61 ? 5 : *list == 8 ? 6 : *list == 0x10 ? 9 + 4 * (list[1] << 8 | list[2]) : 1;
            }
            mesh = list < end ? findMesh(list, end - list, places) : NULL;
            if (mesh == NULL) break;
            drawMesh(mesh);
            list += mesh->bytes;
        }
    }
}
