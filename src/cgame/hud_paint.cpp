#include "hud_paint.h"

namespace XmodHud {
static PaintRole currentRole = PaintRole::Other;
PaintRole CurrentPaintRole() { return currentRole; }
static float glyphScaleX, glyphScaleY;
float PaintGlyphScaleX() { return glyphScaleX; }
float PaintGlyphScaleY() { return glyphScaleY; }
PaintScope::PaintScope(PaintRole role,float x,float y)
    : previous_(currentRole), previousX_(glyphScaleX), previousY_(glyphScaleY) {
    currentRole=role;
    glyphScaleX=x;
    glyphScaleY=y;
}
PaintScope::~PaintScope() {
    currentRole=previous_;
    glyphScaleX=previousX_;
    glyphScaleY=previousY_;
}
}
