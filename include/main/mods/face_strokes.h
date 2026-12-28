#ifndef __MODS_FACE_STROKES_H_
#define __MODS_FACE_STROKES_H_

#include "main/ui/ui_records.h"

// The Dry Bones, Hammer Bros, Koopas and Paratroopas have the same face picture in nearly every color, so each gets an
// outline in its own color.
// Call it when UI_TAG_GLYPH_SHEETS is loaded and converted: every screen and the match draw their faces from it.
void faceStrokes_add(TextureHeader* glyphSheets);

#endif // !__MODS_FACE_STROKES_H_
