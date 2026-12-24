#pragma once

namespace XmodHud {
enum class PaintRole { Other, Text, Shadow };

PaintRole CurrentPaintRole();
float PaintGlyphScaleX();
float PaintGlyphScaleY();

// Color cannot distinguish black text from a text's black shadow.
class PaintScope {
public:
    explicit PaintScope(PaintRole role, float glyphX=0, float glyphY=0);
    ~PaintScope();
    PaintScope(const PaintScope &) = delete;
    PaintScope &operator=(const PaintScope &) = delete;
private:
    PaintRole previous_;
    float previousX_, previousY_;
};
}
