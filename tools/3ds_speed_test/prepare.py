#!/usr/bin/env python3
"""Copies the game's C source to a work folder and changes the few places that only the GameCube compiler accepts.

    python tools/3ds_speed_test/prepare.py OUTPUT_DIR [--graphics]
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(sys.argv[1]).resolve()
GRAPHICS = "--graphics" in sys.argv[2:]
FOLDERS = ("src/main", "src/game", "src/menus", "libs/C3/src", "libs/Dolphin/src/mtx", "libs/Dolphin/src/gd", "libs/PowerPC_EABI_Support/src/MSL_C/MSL_Common_Embedded/Math")
SKIP = {"src/main/movie/movie.c", "libs/C3/src/skinning/GQRSetup.c", "libs/C3/src/skinning/SKNAsm.c", "libs/C3/src/skinning/SKNControl.c", "libs/Dolphin/src/mtx/vec.c", "libs/Dolphin/src/mtx/psmtx.c",
        "libs/Dolphin/src/mtx/mtx44vec.c"}

COPY_LOOP = re.compile(r"asm \{\s*mr r27, lookBack\s*mtctr repetition\s*\}.*?bdnz loop \}[^\n]*\n", re.S)


def unpacker(text):
    text = re.sub(r"asm \{\s*lis v.*?\}", "v = &gDataDecompressorValues;", text, flags=re.S)
    text = re.sub(r"asm \{ subf bytesLeft, repetition, src \}", "bytesLeft = (s32)src - repetition;", text)
    return COPY_LOOP.sub("dst = v->DataWriteTop;\n            do { *dst = *(dst - lookBack); dst++; } while (--repetition);\n", text)


def own_statics(*names):
    def change(text):
        for name in names:
            text = re.sub(rf"^static (?=[^\n;(]*\b{name}\b)", "", text, flags=re.M)
        return text
    return change


def replaced(*pairs):
    def change(text):
        for old, new in pairs:
            text, count = re.subn(old, new, text, flags=re.S | re.M)
            if not count:
                sys.exit(f"Not found: {old}")
        return text
    return change


CHANGES = {
    "src/main/file/dvdsys.c": replaced((r"^void\* ARAMTransfer\(", "void* ARAMTransferOnThreads(")),  # shim/files.c has it
    "src/main/mods/new_parks.c": own_statics("ownFiles"),
    "src/game/match_setup/game_rel_entry.c": replaced((r"\b_prolog\b", "gameProlog"), (r"\b_epilog\b", "gameEpilog")),
    "src/game/minigame/minigame_winner_spotlight.c": lambda t: t.replace("0xCC008000", "fifoSink"),
    # Words of its display lists are at odd addresses, where this processor can only read and write whole numbers
    "src/main/graphics/sprt.c": lambda t: re.sub(r"\*\((u16|u32)\*\)", r"*(Loose_\1*)", t).replace("spriteWhiteTexture[8] =", "spriteWhiteTexture[8] __attribute__((aligned(32))) =").replace("currentSpriteLayer >= spriteCover", "noPicture || currentSpriteLayer >= spriteCover"),
    # No sounds are loaded
    "src/main/sound/sound_setup.c": replaced((r"(audioFileDescriptors\.files\[task->fileIndex\] = )ARAMTransfer\([^;]*;", r"\1speedTest_makeSoundFile();")),
    # The code is already there
    "src/main/system/rel_loader.c": replaced(
        (r"#define LINK_REL\(node\) \{.*?\n\}", "#define LINK_REL(node) speedTest_startCode((node)->loaderState == REL_LOADER_LINK_GAME);"),
        (r"module = node->module; *\\\n *\(\(void \(\*\)\(void\)\)module->epilog\)\(\); *\\\n *OSUnlink\(&module->info\); *\\", r"speedTest_endCode(); \\"),
        (r"node->module = \(OSModuleHeader\*\)ARAMTransfer\([^;]*;", "")),
    "libs/C3/src/control/control.c": lambda t: re.sub(r"\bcosf\b", "cosfOwn", re.sub(r"\bsinf\b", "sinfOwn", t)),
    # A step without a picture skips what only shows; shim/picture.c has the other half of this
    "libs/C3/src/actor/act.c": replaced((r"^void ACTBuildMatrices\(", "void ACTBuildMatricesNow("), (r"^int ACTGetVisibility\(", "int ACTGetVisibilityNow("),
                                             (r"(^void ACTRender\([^{]*\{.*?    sBone\* bone;\n)", r"\1\n    showLateMatrices(actor);\n"),
                                             (r"(^void ACTApplySkinning\(Actor\* actor\) \{\n)", r"\1    if (!(actor->drawFlags & ACT_DRAW_ANY_VIEW(ACT_DRAW_VISIBILITY_MASK)) || isResting(actor)) return;\n"),
                                             # for the GameCube's graphics chip to light bodies; here bending them turns their normals too
                                             (r"actor->skinObject->lightingData != NULL\) \{(\s*PSMTXInverse\(bone->skinMtx)", r"0) {\1"),
                                             (r"(    if \(actor->rootMotionStartBone != actor->rootMotionEndBone\) \{\n)", r"\1        poseLateChain(actor, actor->rootMotionStartBone);\n        poseLateChain(actor, actor->rootMotionEndBone);\n")),
    "libs/C3/src/actor/actorAnim.c": replaced((r"^void AnimateActorBones\(", "void AnimateActorBonesNow("), (r"(    struct ANIMAnimTrack\* track = NULL;\n)(\n    for)", r"\1    buildLateMatrices(actor);\n\2")),
    "libs/C3/src/anim/animPipe.c": replaced((r"        if \(1\.0f - value > 0\.000001f\) \{\n", r"        if (posesOnlyShow && value >= 0.0f) {\n            quickTurnShares(value, time, &first, &second);\n        } else if (1.0f - value > 0.000001f) {\n"),
                                            (r"(    ANIMGetKeyFrameFromTrack\(animPipe->currentTrack, animPipe->time, &currentFrame)", r"    if (posesAreLate && !(animPipe->currentTrack->animType & ANIM_TYPE_MTX)) goto advance;\n\1"),
                                            (r"^    (animPipe->unk04 = animPipe->time;)", r"advance:\n    \1")),
    "src/main/model/morph_tracks.c": replaced(
        (r"^void applyMorphTrack\(", "void applyMorphTrackNow("),
        (r"(\} else if \(elemSize == 1\) \{.*?start = rec->spans\[k\]\.start;\n)\s*for \(j = 0.*?\n {28}\}\n", r"""\1                            n = rec->spans[k].count * comps;
                            morphBytes(dst + start * comps, srcA + off, srcB + off, n, w24, morphBias);
                            off += n;
"""),
        (r"(\} else if \(elemSize == 2\) \{.*?start = rec->spans\[k\]\.start;\n)\s*for \(j = 0.*?\n {28}\}\n", r"""\1                            n = rec->spans[k].count * comps;
                            morphHalves((s16*)dst + start * comps, srcA + off, srcB + off, n, w16, morphBias);
                            off += n * 2;
""")),
    "src/main/model/bone_look_at.c": replaced((r"(    actor = entry->actor;\n)", r"\1    buildLateMatrices(actor);\n")),
    "src/main/model/body_physics.c": replaced(
        (r"(    actor = hugeAnimStruct\.actorTables\[0\]->entries\[obj->actorSlot\]\.actor;\n)", r"\1    buildLateMatrices(actor);\n"),
        (r"(void trackedBodyUpdate\([^{;]*\{)", r"\1 buildLateMatrices(actor);")),
    "src/game/mods/replay_contact.c": replaced((r"(    actor = getAnimObjectActor\(\(CharacterModel\*\)batter\)->actor;\n)", r"\1    buildLateMatrices(actor);\n")),
    # A picture is drawn in the step that made it, so nothing waits in the other of the two lists
    # 25 to 27: the second ball of Wario's and Waluigi's star pitch, and its shadow (see ball_visuals.c below)
    "src/main/model/model.c": replaced((r"stadiumDrawHooks\[drawBufferIndex == 0\]", "stadiumDrawHooks[drawBufferIndex]"),
        (r"#define BALL_MODEL_COUNT 25", "#define BALL_MODEL_COUNT 28"), (r"for \(i = 0; i < 25; i\+\+\)", "for (i = 0; i < BALL_MODEL_COUNT; i++)"),
        (r"(ballModelFileSets\[0x54\] = \{[^}]*?22, 23, )0, 0, 0,", r"\g<1>12, 13, 1,")),
    # Those pitches show the ball in two places, in one at every odd step and in the other at every even one. With a picture every
    # second step that is always the same place, so here both balls are drawn in every picture
    "src/game/ball/ball_visuals.c": replaced(
        (r"(    BALL_MODELS\[16\]\.visible = FALSE;\n)", r"\1    BALL_MODELS[25].visible = BALL_MODELS[26].visible = BALL_MODELS[27].visible = FALSE;\n    secondBall = NULL;\n"),
        (r"^(void ballAnimations\(void\) \{)", r"static BallModel* secondBall;\n\n\1"),
        (r"SWERVING && \(g_Pitcher\.pitchTotalTimeCounter & 1\)\) \{\n        model->pos\.x = (.*?;)\n", r"""SWERVING) {
        secondBall = &BALL_MODELS[g_Pitcher.starPitchType == CAPTAIN_STAR_TYPE_WARIO ? 25 : 26];
        *secondBall = *model;
        secondBall->pos.x = \1
"""),
        (r"(    ballShadow_update\(model->visible\);\n)(    ballVisuals)", r"""    if (secondBall != NULL) {
        secondBall->visible = model->visible;
        baseballCTRLSetScale(scale, scale, scale, secondBall - BALL_MODELS);
    }
\1    if (BALL_MODELS[27].visible) BALL_MODELS[27].visible = BALL_MODELS[BALL_SLOT_SHADOW].visible;
\2"""),
        (r"if \(g_Ball\.framesSinceHit & 1\) \{\n(.*?)        \}\n", r"""{
            models[27] = models[BALL_SLOT_SHADOW];
            models[27].pos.x = g_Ball.warioStarHitCoords[2].x;
            models[27].pos.z = g_Ball.warioStarHitCoords[2].z;
            models[27].visible = TRUE;
            baseballCTRLSetScale(ballShadowScales[0], 1.0f, ballShadowScales[0], 27);
        }
"""),
        (r"SWERVING && \(g_Pitcher\.pitchTotalTimeCounter & 1\)\) \{\n        models\[BALL_SLOT_SHADOW\]\.pos\.x = (.*?;)\n", r"""SWERVING) {
        models[27] = models[BALL_SLOT_SHADOW];
        models[27].pos.x = \1
        models[27].visible = TRUE;
        baseballCTRLSetScale(ballShadowScales[0], 1.0f, ballShadowScales[0], 27);
""")),
    "src/game/stadium/stadium_draw.c": replaced((r"!drawBufferIndex", "drawBufferIndex")),
    "src/game/stadium/stadium_framework.c": replaced(
        (r"(PSMTXConcat\(view, obj->worldMtx, world\);\n)", r"""\1            if (noPicture) {
                if (obj->effect != NULL && HAZARDS_ANIMATE && obj->nodeDrawFlags != 0) advanceMorphTrack(&obj->effect->ctl);
                continue;
            }
"""),
        (r"(    if \(g_d_GameSettings\.StadiumID == STADIUM_ID_WARIO_PALACE &&\n[^{]*\{\n        palace_sortObjectsByDepth)", r"    if (noPicture) return;\n\1"),
        # Those that are out of sight need no light, and the lights stay where they are for the rest
        (r"(                PSMTXConcat\(view, obj->worldMtx, world\);\n)(            if \(noPicture\) \{.*?                if \(obj->fadeByDepth\))", r"""                if (!(obj->nodeDrawFlags & ACT_DRAW_VISIBILITY_MASK) && obj->preDraw == NULL && obj->postDraw == NULL) continue;
\1\2"""),
        (r"(                for \(j = 0; j < STADIUM_LIGHT_COUNT; j\+\+\) )(\{\n                    LITXForm)", r"\1if (!areLightsPlaced) \2"),
        (r"(                CTRLBuildMatrix\(\(Control\*\)obj, local\);\n                PSMTXInverse)", r"                areLightsPlaced = TRUE;\n\1"),
        (r"(    StadiumObject\* obj;\n    StadiumLightInput\* light;\n)", r"\1    BOOL areLightsPlaced = FALSE;\n")),
    "src/game/stadium/sta_c4.c": replaced((r"        for \(x = 0; x < 128; x\+\+\) \{\n            for \(y = 0; y < 128; y\+\+\) \{\n                if \(y == 0\) \{\n                    prev = noiseTex.*?\n        \}\n", "        scrollNoise(noiseTex);\n"),
        # The water wobbles what was drawn there, for which the screen would have to be copied: here the bottom just shows. The
        # numbers are drawn as before, as the match gets its own from the same row
        (r"(^void peachGarden_drawFountainPool\(void\* view\) \{\n).*?(^\}\n)", r"\1    int i;\n\n    for (i = 0; i < 800; i++) rand();\n\2")),
    # The same for the haze over the whole screen
    "src/main/graphics/screen_capture.c": replaced((r"(^void drawBlurOverlay\(void\) \{\n).*?(^\}\n)", r"""\1    int i;

    if (screenBlurState.flags & UI_BLUR_JITTER) {
        for (i = 0; i < 2 * 81; i++) rand();
    }
    screenBlurState.repeat = 0;
\2""")),
    "src/main/ui/ui_keyframe.c": replaced(
        (r"(            fromColor = \(\(UIKeyframe\*\)fromRow\))", r"            if (i != 0 && colorStep == 0) { out->colors[i] = out->colors[0]; continue; }\n\1"),
        (r"PSMTXTrans\(trans, -pivotX, -pivotY, 0\.0f\);(\s*PSMTXScale\([^;]*;\s*)PSMTXConcat\(scale, trans, scale\);", r"\1scale[0][3] = scale[0][0] * -pivotX, scale[1][3] = scale[1][1] * -pivotY;"),
        (r"PSMTXTrans\(trans, pivotX, pivotY, 0\.0f\);(\s*if \(from->onPath\).*?)PSMTXConcat\(trans, scale, dest\);", r"trans[0][3] = pivotX, trans[1][3] = pivotY, trans[2][3] = 0.0f;\1PSMTXCopy(scale, dest);\n    for (i = 0; i < 3; i++) dest[i][3] += trans[i][3];")),
    # This walk only tells an element's children where its parts are, and few elements have children
    "src/main/ui/ui_draw.c": replaced(
        # Parts that only almost touch leave a line of dots between them, as on the scoreboard: a thousandth of the number is exact enough
        (r"(^static void SetVertexPos)", r"""static inline f32 rounded(f32 f) {
    union { f32 f; u32 w; } u;

    u.f = f;
    u.w = (u.w + 0x1000) & ~0x1FFF;
    return u.f;
}

\1"""),
        (r"(    vtx->pos\.x = )corner\[0\];(\n    vtx->pos\.y = )corner\[1\];", r"\1rounded(corner[0]);\2rounded(corner[1]);"),
        (r"(^int runUIElementAttachCallbacks\([^{]*\{.*?\n    do \{\n        part = \*partPtr--;\n)", r"\1        if (!isPartWanted(path)) { path[1] += 1; continue; }\n"),
        (r"if \(frames\[0\]\.mode == UI_KEYFRAME_ELEMENT\) (\{\s*childFrame)", r"if (0) \1"), # a child's part is in its parent's own element
        (r"(    for \(i = 0; i < 4; i\+\+\) \{\n)(        r\[i\])", r"""    u32 first = block->colors[0].rgba;

\1        if (i != 0 && block->colors[i].rgba == first) { block->colors[i] = block->colors[0]; continue; }
\2"""),
        (r"(    partPtr = &elem->parts\[elementIndex\];\n    uiSprite\._7F = 0;\n)(    corners =|\n)", r"\1    if (noPicture && uiSprite.drawCallback == NULL) return result;\n\2"),
        (r"for \(i = 0; i < 2; i\+\+\)( \{\s*switch)", r"frames[1].mode = UI_KEYFRAME_NONE;\n                for (i = 0; i < (noPicture ? 1 : 2); i++)\1"),
        (r"flagBits \|= blendUIKeyframes\([^;]*;\s*PSMTXConcat\(mtx, m1, m1\);\s*modulateColors\(&block, tint\);", r"if (!noPicture) { \g<0> }")),
    # Most of the 864 records are never used
    "src/main/ui/spani_default.c": replaced(
        (r"(            rec = &menuGraphicsStructures\[i\];\n)", r"            if (i >= usedRecords) usedRecords = i + 1;\n\1"),
        (r"^(UIRecord\* currentUIRecord;)", r"""\1
static int usedRecords; // those from here on were never used
int isPartWanted(const s16* path) {
    UIRecord* child;

    for (child = currentUIRecord->firstChild; child != NULL; child = child->next) {
        if (child->anchorSub == path[1] && child->parent->elementIndex == path[0]) return TRUE;
    }
    return FALSE;
}"""),
        (r"for \(; i < \(s32\)uiDrawLoopEnd; rec\+\+", "for (; i < (s32)uiDrawLoopEnd && i < usedRecords; rec++"),
        (r"(            child->drawColor\.channels\[0\] = .*?)(            child->attachedThisFrame)", r"            if (!noPicture) {\n\1            }\n\2")),
    "src/main/file/disk_read.c": unpacker,
    "src/main/mcard/mcard.c": own_statics("mcardWorkArea", "mcardStat", "mcardComment", "mcardFileName", "mcardSerialNo"),
    "src/main/graphics/shadow_blob.c": own_statics("g_ShadowBlobTable"),
    "src/game/ball/collision_primitives.c": lambda t: re.sub(r"\bVECSubtract\(", "subtract(", re.sub(r"^BOOL checkTriangleCollisions\(.*?^\}\n", """static inline void subtract(const Vec* a, const Vec* b, Vec* out) {
    out->x = a->x - b->x, out->y = a->y - b->y, out->z = a->z - b->z;
}
""", t, flags=re.S | re.M)),  # shim/collision.c has checkTriangleCollisions
    # most of what is tested is in the picture with its first corner
    "libs/C3/src/control/frustum.c": replaced(
        (r"    PSMTXMultVecArray\(mtx, box, worldBox, 8\);\n    PSMTX44MultVecArray\([^;]*;\n", ""),
        (r"(    do \{\n)(        f = \(clipBox\[i\]\.x < -1\.0f\))", r"\1        PSMTXMultVec(mtx, &box[i], &worldBox[i]);\n        PSMTX44MultVec(cullFrustums[slot].proj, &worldBox[i], &clipBox[i]);\n\2")),
}

# The graphics test uses the SDK's own graphics functions, whose writes to the graphics chip go to gfx/registers.c
GX_FILES = ("GXAttr", "GXBump", "GXDisplayList", "GXFrameBuf", "GXGeometry", "GXLight", "GXPixel", "GXTev", "GXTexture", "GXTransform")
C_PARTS = """
static void copyWords(void* to, const void* from, int count) { u32* t = to; const u32* f = from; while (count--) *t++ = *f++; }
"""
BODIES = {
    "WriteProjPS": "copyWords(fifo, src, 6); fifo += 24;",
    "Copy6Floats": "copyWords((void*)dst, (void*)src, 6);",
    "WriteMTXPS4x3": "copyWords(fifo, src, 12); fifo += 48;",
    "WriteMTXPS4x2": "copyWords(fifo, src, 8); fifo += 32;",
    "WriteMTXPS3x3": "copyWords(fifo, src[0], 3); copyWords(fifo + 12, src[1], 3); copyWords(fifo + 24, src[2], 3); fifo += 36;",
    "PushLight": "copyWords(fifo, lt_obj, 16); fifo += 64;",
}


def to_registers(text):
    """Writes to the graphics chip's pipe become calls."""
    text = re.sub(r"#define GX_WRITE_(\w+)\(val\) .*", lambda m: f"#define GX_WRITE_{m[1]}(val) fifoPut_{m[1].lower()}(val)", text)
    text = re.sub(r"\bGXWGFifo\.(\w+)\s*= ([^;]*);", r"fifoPut_\1(\2);", text)
    text = text.replace("&GXWGFifo", "fifo").replace("(volatile void*)GXFIFO_ADDR", "fifo").replace("(void*)GXFIFO_ADDR", "fifo")
    text = re.sub(r"#define GX_BP_LOAD_REG\(data\).*?\n\n", "#define GX_BP_LOAD_REG(data) gfx_bp(data);\n\n", text, flags=re.S)
    text = re.sub(r"#define GX_CP_LOAD_REG\(addr, data\).*?\n\n", "#define GX_CP_LOAD_REG(addr, data) gfx_cp(addr, data);\n\n", text, flags=re.S)
    text = re.sub(r"#define GX_XF_LOAD_REG_HDR\(addr\).*?\n\n", "#define GX_XF_LOAD_REG_HDR(addr) gfx_xf(addr);\n\n", text, flags=re.S)
    text = re.sub(r"#define GX_XF_LOAD_REG\(addr, data\).*?\n\n", "#define GX_XF_LOAD_REG(addr, data) gfx_xfRegister(addr, data);\n\n", text, flags=re.S)
    for name, body in BODIES.items():
        text = re.sub(rf"^((?:static |inline |void )+{name}\([^)]*\))\s*\{{.*?^\}}", lambda m: f"{m[1]} {{ {body} }}", text, flags=re.S | re.M)
    return text.replace('#include "Dolphin/gx.h"\n', '#include "Dolphin/gx.h"\n' + C_PARTS, 1) if "copyWords" in text else text


def keep_c_functions(text):
    """Drops the functions that are written in assembly or use it. shim/matrix.c has those in C."""
    out, at = [], 0
    for start in re.finditer(r"^(?:asm |static |inline |const )*[A-Za-z_][\w ]*[ *]+\w+\([^;{}]*\)\s*\{", text, flags=re.M):
        if start.start() < at:
            continue
        depth, end = 1, start.end()
        while depth:
            depth += {"{": 1, "}": -1}.get(text[end], 0)
            end += 1
        out.append(text[at:start.start()])
        body = text[start.start():end]
        out.append("" if re.search(r"\basm\b|\bregister\b", body) else body)
        at = end
    return "".join(out) + text[at:]


def main():
    wanted = set()
    gx = "libs/Dolphin/src/gx"
    for folder in (*FOLDERS, gx) if GRAPHICS else FOLDERS:
        for path in sorted((ROOT / folder).rglob("*.c")):
            name = path.relative_to(ROOT).as_posix()
            if name in SKIP or (folder == gx and path.stem not in GX_FILES):
                continue
            text = path.read_text(encoding="utf-8", errors="surrogateescape")
            text = re.sub(r"static inline f64 fabs\(", "static inline f64 fabsOwn(", text)
            if "fabsOwn(" in text:
                text = re.sub(r"(static inline f64 fabsOwn\(.*?\n\})", r"\1\n#define fabs fabsOwn", text, count=1, flags=re.S)
            if name in CHANGES:
                text = CHANGES[name](text)
            if GRAPHICS:
                text = to_registers(text)
                if name.endswith("geoPalette/DisplayObject.c"):  # the same objects again are drawn from what gfx/object.c kept
                    text, count = re.subn(r"(static void DODrawStates\(.*?)(    state = .*?\{\n)(.*?\n    \}\n)", r"\1    if (gfx_drawKept(dispObj, camera)) return;\n\2        gfx_noteState(dispObj, i);\n\3    gfx_keepObject();\n", text, count=1, flags=re.S)
                    assert count == 1
                if name.endswith("gx/GXTexture.c"):  # a picture has to start at a multiple of 32 bytes, for which GCC needs to be told
                    text = re.sub(r"(^void GXInitTexObj\([^{]*\{.*?)(\n\tmemset|\n\n)", r"\1" + "\n\tif ((u32)imagePtr & 31) gfx_unknown(\"a picture at an odd place\", (u32)imagePtr);" + r"\2", text, count=1, flags=re.S | re.M)
            if name.startswith("libs/Dolphin/src/mtx/"):
                text = keep_c_functions(text)
            text = f'#line 1 "{name}"\n{text}'
            target = OUT / name
            wanted.add(target)
            target.parent.mkdir(parents=True, exist_ok=True)
            data = text.encode("utf-8", errors="surrogateescape")
            if not target.exists() or target.read_bytes() != data:  # an unchanged file isn't compiled again
                target.write_bytes(data)
    sdk = ROOT / "libs/Dolphin/include"
    for path in sorted(sdk.rglob("*.h")):  # writes to the graphics chip and the console's fixed addresses go to plain memory
        text = path.read_text(encoding="utf-8", errors="surrogateescape")
        text = text.replace("#define GXFIFO_ADDR 0xCC008000", "extern unsigned char fifoSink[32];\n#define GXFIFO_ADDR fifoSink")
        if GRAPHICS:
            text = to_registers(text)
        target = OUT.parent / "inc" / path.relative_to(sdk)
        target.parent.mkdir(parents=True, exist_ok=True)
        data = text.encode("utf-8", errors="surrogateescape")
        if not target.exists() or target.read_bytes() != data:
            target.write_bytes(data)
    for path in OUT.rglob("*.c"):
        if path not in wanted:
            path.unlink()


main()
