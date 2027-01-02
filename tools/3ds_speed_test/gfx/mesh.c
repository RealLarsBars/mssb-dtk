#include "mesh.h"

#define MESHES 3072
static Mesh* meshes; // in the chip's memory, as there is much room
static Mesh* table[2048];
static u32 meshCount;

void readLayout(Layout* out, u32 format) {
    static const u8 sizes[8] = { 1, 1, 2, 2, 4, 0, 0, 0 }, colorSizes[8] = { 2, 3, 4, 2, 3, 4, 0, 0 };
    u32 low = cpReg[0x50], high = cpReg[0x60], a = cpReg[0x70 + format], b = cpReg[0x80 + format], c = cpReg[0x90 + format];
    u32 i;

    memset(out, 0, sizeof(*out));
    for (i = 0; i < 9; i++) out->skip += low >> i & 1;
    out->bytes = out->skip;
    for (i = 0; i < ATTRIBUTES; i++) {
        Attribute* part = &out->parts[i];
        u32 shift = 0, bytes;

        part->how = i < 4 ? low >> (9 + 2 * i) & 3 : high >> (2 * (i - 4)) & 3;
        if (part->how == 0) continue;
        switch (i) {
        case 0: part->count = 2 + (a & 1), part->form = a >> 1 & 7, shift = a >> 4 & 31; break;
        case 1: part->count = a >> 9 & 1 ? 9 : 3, part->form = a >> 10 & 7, shift = part->form == 1 ? 6 : part->form == 3 ? 14 : 0; break;
        case 2: part->count = 1, part->form = a >> 14 & 7; break;
        case 3: part->count = 1, part->form = a >> 18 & 7; break;
        case 4: part->count = 1 + (a >> 21 & 1), part->form = a >> 22 & 7, shift = a >> 25 & 31; break;
        case 5: part->count = 1 + (b & 1), part->form = b >> 1 & 7, shift = b >> 4 & 31; break;
        case 6: part->count = 1 + (b >> 9 & 1), part->form = b >> 10 & 7, shift = b >> 13 & 31; break;
        case 7: part->count = 1 + (b >> 18 & 1), part->form = b >> 19 & 7, shift = b >> 22 & 31; break;
        case 8: part->count = 1 + (b >> 27 & 1), part->form = b >> 28 & 7, shift = c & 31; break;
        case 9: part->count = 1 + (c >> 5 & 1), part->form = c >> 6 & 7, shift = c >> 9 & 31; break;
        case 10: part->count = 1 + (c >> 14 & 1), part->form = c >> 15 & 7, shift = c >> 18 & 31; break;
        case 11: part->count = 1 + (c >> 23 & 1), part->form = c >> 24 & 7, shift = c >> 27 & 31; break;
        }
        bytes = i == 2 || i == 3 ? colorSizes[part->form] : sizes[part->form] * part->count;
        part->scale = part->form == 4 ? 1.0f : 1.0f / (1u << shift);
        part->bytes = part->how == 1 ? bytes : part->how - 1;
        part->data = gameAddress(cpReg[0xA0 + i]);
        part->step = cpReg[0xB0 + i] & 255;
        out->bytes += part->bytes;
    }
}

u32 readColor(const u8* from, u32 form) {
    u32 c = from[0] << 8 | from[1];

    switch (form) {
    case 0: return (c >> 11) * 255 / 31 << 24 | (c >> 5 & 63) * 255 / 63 << 16 | (c & 31) * 255 / 31 << 8 | 255;
    case 1: case 2: return from[0] << 24 | from[1] << 16 | from[2] << 8 | 255;
    case 3: return (c >> 12) * 17 << 24 | (c >> 8 & 15) * 17 << 16 | (c >> 4 & 15) * 17 << 8 | (c & 15) * 17;
    case 4: c = from[0] << 16 | from[1] << 8 | from[2];
        return (c >> 18) * 255 / 63 << 24 | (c >> 12 & 63) * 255 / 63 << 16 | (c >> 6 & 63) * 255 / 63 << 8 | (c & 63) * 255 / 63;
    default: return from[0] << 24 | from[1] << 16 | from[2] << 8 | from[3];
    }
}

BOOL isKept(void) { return (cpReg[0x50] >> 9 & 3) >= 2; }

static f32 number(const u8* from, u32 form) {
    switch (form) {
    case 0: return *from;
    case 1: return *(s8*)from;
    case 2: return *(u16*)from;
    case 3: return *(s16*)from;
    default: return *(f32*)from;
    }
}
static inline u16 half(u32 v) { return (v & 255) << 8 | (v >> 8 & 255); }

// Two numbers at once: the processor reads words from any address
static inline u32 pairAt(const u8* base, u32 offset) { u32 out; __asm__("ldr %0, [%1, %2]" : "=r"(out) : "r"(base), "r"(offset) : "memory"); return out; }
static inline u32 turned(u32 pair) { u32 out; __asm__("rev16 %0, %1" : "=r"(out) : "r"(pair)); return out; }
static inline u32 highHalf(const u8* from, u32 shift) { return *(const u16*)from << shift >> 8 & 255; }

// Bent bodies have short normals, down to a tenth of the full length: only their directions count. At most 8: gatherPlaces moves
// two of them up in one word
static u32 normalShiftOf(const Mesh* mesh) {
    const Attribute* normal = &mesh->from[1];
    u32 i, k, shift = 0;
    int longest = 0;

    if (!(mesh->flags & HAS_NORMAL) || normal->form != 3) return 0;
    for (i = 0; i < mesh->vertices; i++) {
        const s16* n = (const s16*)(normal->data + mesh->sources[i * 2 + 1] * normal->step);

        for (k = 0; k < 3; k++) {
            if (n[k] > longest) longest = n[k];
            if (-n[k] > longest) longest = -n[k];
        }
    }
    while (longest != 0 && shift < 8 && longest << (shift + 1) < 0x5000) shift++; // with room for a body that stretches
    return shift;
}

// The places and normals of all corners, as the game has them now
static void gatherPlaces(Mesh* mesh) {
    const Attribute *place = &mesh->from[0], *normal = &mesh->from[1];
    const u16* from = mesh->sources;
    u8* to = mesh->placeData;
    u32 i, k;

    if (!(mesh->flags & WIDE_PLACE) && place->count == 3 && (!(mesh->flags & HAS_NORMAL) || normal->form == 3)) { // the usual one
        const u8 *places = place->data, *normals = normal->data;
        u32 step = place->step, normalStep = normal->step;
        u32 *out = (u32*)to, shift = mesh->normalShift;

        if (mesh->flags & HAS_NORMAL) {
            for (i = mesh->vertices; i != 0; i--, from += 2, out += 3) {
                u32 both = *(const u32*)from, p = (both >> 16) * step, n = (both & 0xFFFF) * normalStep;
                u32 xy = pairAt(places, p), z = *(const u16*)(places + p + 4), normalXY = pairAt(normals, n) << shift;
                u32 normalZ = (u32)*(const u16*)(normals + n + 4) << shift;

                out[0] = turned(xy);
                out[1] = turned(z << 16 | 1);
                out[2] = (normalXY & 0xFF000000) | (normalXY & 0xFF00) << 8 | (normalZ & 0xFF00);
            }
        } else {
            for (i = mesh->vertices; i != 0; i--, from += 2, out += 2) {
                const u16* p = (const u16*)(places + from[0] * step);

                out[0] = __builtin_bswap32((u32)p[1] << 16 | p[0]);
                out[1] = __builtin_bswap32(1 << 16 | p[2]);
            }
        }
        return;
    }
    for (i = 0; i < mesh->vertices; i++, from += 2) {
        const u8* p = place->data + from[0] * place->step;
        u32 size = place->form == 4 ? 4 : place->form >= 2 ? 2 : 1;

        if (mesh->flags & WIDE_PLACE) {
            for (k = 0; k < 3; k++, to += 4) *(u32*)to = reversed(floatWord(k < place->count ? number(p + k * size, place->form) : 0.0f));
        } else {
            for (k = 0; k < 3; k++, to += 2) *(u16*)to = k < place->count ? half(((u16*)p)[k]) : 0;
            *(u16*)to = half(1), to += 2;
        }
        if (mesh->flags & HAS_NORMAL) {
            const u8* n = normal->data + from[1] * normal->step;

            for (k = 0; k < 3; k++) {
                *to++ = normal->form == 1 ? n[k] : normal->form == 3 ? highHalf(n + k * 2, mesh->normalShift) : (u8)(s8)(((f32*)n)[k] * 64.0f);
            }
            *to++ = 0;
        }
    }
}

static u32 lookChanges(const Mesh* mesh) {
    u32 sum = mesh->colorPages.first != NO_PAGE ? changesOfPages(mesh->colorPages.first, mesh->colorPages.last) : 0;

    return mesh->firstPages.first != NO_PAGE ? sum + changesOfPages(mesh->firstPages.first, mesh->firstPages.last) : sum;
}

static u32 placeChanges(const Mesh* mesh) {
    u32 sum = changesOfPages(mesh->placePages.first, mesh->placePages.last);

    return mesh->flags & HAS_NORMAL ? sum + changesOfPages(mesh->normalPages.first, mesh->normalPages.last) : sum;
}

#define SPOTS 16384
static u16 spots[SPOTS]; // finds a corner that was there already
static u32 spotCount; // in use for this list, a power of two
static const u8* corners[16384];
static u16 triangles[3 * 16384];

static u32 cornerNumber(Mesh* mesh, const u8* corner, u32 bytes) {
    u32 hash = 2166136261u, i, at;

    for (i = 0; i < bytes; i++) hash = (hash ^ corner[i]) * 16777619;
    for (at = (hash ^ hash >> 15) & (spotCount - 1); spots[at] != 0xFFFF; at = (at + 1) & (spotCount - 1)) {
        const u8* other = corners[spots[at]];
        for (i = 0; i < bytes && corner[i] == other[i]; i++) {}
        if (i == bytes) return spots[at];
    }
    spots[at] = mesh->vertices;
    corners[mesh->vertices] = corner;
    return mesh->vertices++;
}

static BOOL readList(Mesh* mesh, const u8* list, u32 size, const Layout* layout) {
    const u8 *start = list, *end = list + size;

    for (spotCount = 64; spotCount < SPOTS && spotCount * layout->bytes < size * 2; spotCount *= 2) {}
    memset(spots, 0xFF, spotCount * sizeof(spots[0]));
    while (list < end) {
        u32 kind = *list, count, i, first = 0, before = 0, last = 0;

        mesh->bytes = list - start;
        if (kind != 0 && kind < 0x80) return TRUE; // a setting
        if (kind == 0) {
            list++;
            continue;
        }
        count = list[1] << 8 | list[2];
        list += 3;
        if (mesh->vertices + count > SPOTS - 64 || mesh->indices + count * 3 > 3 * 16384) {
            gfx_unknown("a list with too many corners", mesh->vertices);
            return FALSE;
        }
        for (i = 0; i < count; i++, list += layout->bytes) {
            u32 number = cornerNumber(mesh, list + layout->skip, layout->bytes - layout->skip), k = mesh->indices;
            BOOL isWhole = FALSE;
            u32 a = 0, b = 0;

            switch (kind & 0xF8) {
            case 0x80: case 0x88: // squares
                if (i % 4 == 0) first = number;
                isWhole = i % 4 >= 2, a = first, b = last;
                break;
            case 0x90:
                isWhole = i % 3 == 2, a = before, b = last;
                break;
            case 0x98: // a strip, where every second one is turned
                isWhole = i >= 2, a = i & 1 ? last : before, b = i & 1 ? before : last;
                break;
            case 0xA0: // a fan
                if (i == 0) first = number;
                isWhole = i >= 2, a = first, b = last;
                break;
            }
            if (isWhole && a != b && b != number && a != number) {
                triangles[k] = half(a), triangles[k + 1] = half(b), triangles[k + 2] = half(number);
                mesh->indices += 3;
            }
            before = last, last = number;
        }
    }
    mesh->bytes = size;
    return TRUE;
}

static u32 indexAt(const u8* corner, const Attribute* part) { return part->how == 2 ? *corner : corner[0] << 8 | corner[1]; }

static BOOL build(Mesh* mesh, const u8* list, u32 size, Layout* layout, u32 second) {
    Attribute* parts = layout->parts;
    Arena* arena = &arenas[ARENA_MESHES];
    u32 i, k, offsets[ATTRIBUTES], at = 0, colorStart, listStart, sourceStart;
    u8 *colors, *to;
    u16* triangleList;
    const u8 *lastColor = NULL, *lastFirst = NULL;

    if (mesh->placeData != NULL && mesh->listPages.first != NO_PAGE) leaveRoom(ARENA_MESHES, mesh->placeData);
    mesh->placeData = NULL;
    mesh->listPages.first = pageOf(list), mesh->listPages.last = pageOf(list + size - 1);
    mesh->vertices = mesh->indices = 0;
    mesh->bytes = size;
    if (layout->bytes - layout->skip == 0 || !readList(mesh, list, size, layout) || mesh->indices == 0) {
        return FALSE;
    }
    for (i = 0; i < ATTRIBUTES; i++) offsets[i] = at, at += parts[i].bytes;
    parts[AT_SECOND] = parts[second], offsets[AT_SECOND] = offsets[second]; // the one that the stages use
    mesh->flags = (parts[AT_NORMAL].how ? HAS_NORMAL : 0) | (parts[AT_COLOR].how ? HAS_COLOR : 0) | (parts[AT_FIRST].how ? HAS_FIRST : 0)
                | (parts[AT_SECOND].how ? HAS_SECOND : 0) | (parts[AT_PLACE].form != 3 ? WIDE_PLACE : 0)
                | (parts[AT_FIRST].how && parts[AT_FIRST].form != 3 ? WIDE_FIRST : 0) | (parts[AT_SECOND].how && parts[AT_SECOND].form != 3 ? WIDE_SECOND : 0);
    mesh->placeScale = parts[AT_PLACE].scale;
    mesh->firstScale = parts[AT_FIRST].scale;
    mesh->secondScale = parts[AT_SECOND].scale;

    mesh->placeBytes = (mesh->flags & WIDE_PLACE ? 12 : 8) + (mesh->flags & HAS_NORMAL ? 4 : 0);
    mesh->colorBytes = (mesh->flags & HAS_COLOR ? 4 : 0) + (mesh->flags & HAS_FIRST ? (mesh->flags & WIDE_FIRST ? 8 : 4) : 0)
                     + (mesh->flags & HAS_SECOND ? (mesh->flags & WIDE_SECOND ? 8 : 4) : 0);
    colorStart = (mesh->vertices * mesh->placeBytes + 15) & ~15;
    listStart = (colorStart + mesh->vertices * mesh->colorBytes + 15) & ~15;
    sourceStart = (listStart + mesh->indices * 2 + 3) & ~3;
    mesh->placeData = takeMeshRoom(mesh, sourceStart + mesh->vertices * 4);
    if (mesh->placeData == NULL) {
        gfx_unknown("no room for a shape of", mesh->vertices);
        isMeshFull = TRUE;
        return FALSE;
    }
    colors = mesh->placeData + colorStart, triangleList = (u16*)(mesh->placeData + listStart), mesh->sources = (u16*)(mesh->placeData + sourceStart);
    mesh->place = physicalOf(arena, mesh->placeData), mesh->colors = physicalOf(arena, colors), mesh->list = physicalOf(arena, triangleList);
    memcpy(triangleList, triangles, mesh->indices * 2);
    mesh->placeEnd = mesh->normalEnd = 0;
    for (i = 0, to = colors; i < mesh->vertices; i++) {
        u32 place = indexAt(corners[i], &parts[AT_PLACE]), normal = parts[AT_NORMAL].how ? indexAt(corners[i] + offsets[AT_NORMAL], &parts[AT_NORMAL]) : 0;

        mesh->sources[i * 2] = place, mesh->sources[i * 2 + 1] = normal;
        if ((place + 1) * parts[AT_PLACE].step > mesh->placeEnd) mesh->placeEnd = (place + 1) * parts[AT_PLACE].step;
        if ((normal + 1) * parts[AT_NORMAL].step > mesh->normalEnd) mesh->normalEnd = (normal + 1) * parts[AT_NORMAL].step;
        for (k = AT_COLOR; k <= AT_SECOND; k++) {
            const Attribute* part = &parts[k];
            const u8* from;

            if (k == AT_COLOR + 1 || part->how == 0) continue;
            from = corners[i] + offsets[k];
            if (part->how > 1) {
                from = part->data + indexAt(from, part) * part->step;
                if (k == AT_COLOR && from > lastColor) lastColor = from;
                if (k == AT_FIRST && from > lastFirst) lastFirst = from;
            }
            if (k == AT_COLOR) {
                *(u32*)to = readColor(from, part->form), to += 4;
            } else if (part->form == 3) {
                *(u16*)to = half(*(u16*)from);
                *(u16*)(to + 2) = part->count > 1 ? half(((u16*)from)[1]) : 0;
                to += 4;
            } else {
                u32 bytes = part->form == 4 ? 4 : part->form >= 2 ? 2 : 1;
                *(u32*)to = reversed(floatWord(number(from, part->form)));
                *(u32*)(to + 4) = reversed(floatWord(part->count > 1 ? number(from + bytes, part->form) : 0.0f));
                to += 8;
            }
        }
    }
    mesh->from[0] = parts[AT_PLACE], mesh->from[1] = parts[AT_NORMAL];
    mesh->placePages.first = pageOf(mesh->from[0].data), mesh->placePages.last = pageOf(mesh->from[0].data + mesh->placeEnd - 1);
    mesh->normalPages.first = pageOf(mesh->from[1].data), mesh->normalPages.last = pageOf(mesh->from[1].data + mesh->normalEnd - 1);
    mesh->colorPages.first = mesh->firstPages.first = NO_PAGE;
    if (lastColor != NULL) mesh->colorPages.first = pageOf(parts[AT_COLOR].data), mesh->colorPages.last = pageOf(lastColor);
    if (lastFirst != NULL) mesh->firstPages.first = pageOf(parts[AT_FIRST].data), mesh->firstPages.last = pageOf(lastFirst);
    mesh->normalShift = normalShiftOf(mesh);
    mesh->normalScale = 1.0f / (64 << mesh->normalShift);
    gatherPlaces(mesh);
    return TRUE;
}

// For a shadow the corners of the body itself will do, if it was drawn before: whatever else the game says of them, a shadow
// has one color
Mesh* findMesh(const u8* list, u32 size, u32 places) {
    Mesh* mesh = table[((u32)list >> 5 ^ places >> 4 ^ places >> 14) & 2047];

    while (mesh != NULL && (mesh->key[0] != (u32)list || mesh->key[6] != places || mesh->key[13] != size)) mesh = mesh->next;
    return mesh != NULL && (mesh->checked == pictureNumber || refreshMesh(mesh)) ? mesh : NULL;
}

#define LOOSE_MOST 250
Mesh* getMesh(const u8* list, u32 size, u32 second) {
    u32 key[14], i, hash, format, low = cpReg[0x50], high = cpReg[0x60];
    Layout layout;
    Mesh* mesh;
    Mesh** slot;
    BOOL isBuilt, isOld = FALSE;

    format = *list & 7;
    key[0] = (u32)list, key[1] = low, key[2] = high;
    key[3] = cpReg[0x70 + format], key[4] = cpReg[0x80 + format], key[5] = cpReg[0x90 + format];
    key[6] = cpReg[0xA0];
    key[7] = low & 3 << 11 ? cpReg[0xA1] : 0;
    key[8] = low & 2 << 13 ? cpReg[0xA2] : 0;
    key[9] = high & 2 ? cpReg[0xA4] : 0;
    key[10] = high & 8 ? cpReg[0xA0 + second] : 0;
    key[11] = cpReg[0xB0] | cpReg[0xB1] << 8 | cpReg[0xB2] << 16;
    key[12] = cpReg[0xB4] | cpReg[0xB0 + second] << 8 | second << 16;
    key[13] = size;
    hash = key[0] >> 5 ^ key[6] >> 4 ^ key[6] >> 14;
    slot = &table[hash & 2047];
    for (mesh = *slot; mesh != NULL; mesh = mesh->next) {
        for (i = 0; i < 14 && mesh->key[i] == key[i]; i++) {}
        if (i == 14) break;
    }
    if (mesh != NULL && mesh->checked == pictureNumber) {
        return mesh;
    }
    if (mesh != NULL && mesh->isLoose) return mesh;
    if (mesh != NULL && !recording.isOn && mesh->indices != 0 && mesh->looks != lookChanges(mesh)) {
        if (!(mesh->flags & (HAS_NORMAL | HAS_SECOND)) && mesh->vertices <= LOOSE_MOST) {
            mesh->isLoose = TRUE;
            return mesh;
        }
        isOld = TRUE;
    }
    if (mesh == NULL || isOld || !refreshMesh(mesh)) {
        readLayout(&layout, format);
        if (mesh == NULL) {
            if (meshes == NULL) meshes = takeMemory(&arenas[ARENA_MESHES], MESHES * sizeof(Mesh), 32);
            if (meshCount == MESHES || meshes == NULL) {
                gfx_unknown("too many shapes", meshCount);
                isMeshFull = TRUE;
                return NULL;
            }
            mesh = &meshes[meshCount++];
            mesh->placeData = NULL;
            mesh->isLoose = FALSE;
            memcpy(mesh->key, key, sizeof(key));
            mesh->next = *slot, *slot = mesh;
        }
        gfxCounts.newMeshes++;
        mesh->checked = pictureNumber;
        isBuilt = build(mesh, list, size, &layout, second);
        mesh->listPages.last = pageOf(list + mesh->bytes - 1); // it ends where the next setting comes
        mesh->rest = changesOfPages(mesh->listPages.first, mesh->listPages.last), mesh->sum = checksum(list, mesh->bytes);
        if (isBuilt) mesh->moves = placeChanges(mesh), mesh->looks = lookChanges(mesh);
        else mesh->indices = 0;
    }
    return mesh;
}
BOOL refreshMesh(Mesh* mesh) {
    u32 changes, moves;

    if (mesh->listPages.first == NO_PAGE) return FALSE;
    if (mesh->checked == pictureNumber) return TRUE;
    changes = changesOfPages(mesh->listPages.first, mesh->listPages.last);
    if (mesh->rest != changes) {
        if (checksum((const u8*)mesh->key[0], mesh->bytes) != mesh->sum) return FALSE;
        mesh->rest = changes; // it was something else on the same page
    }
    mesh->checked = pictureNumber;
    if (mesh->indices == 0) return TRUE;
    moves = placeChanges(mesh);
    if (moves != mesh->moves) {
        mesh->moves = moves;
        gatherPlaces(mesh);
        gfxCounts.changedMeshes++;
        gfxCounts.vertices += mesh->vertices;
    }
    return TRUE;
}

void gfx_forgetMeshes(void) {
    memset(table, 0, sizeof(table));
    meshCount = 0;
    meshes = NULL;
    forgetRoom(ARENA_MESHES);
}
