#pragma once

namespace XmodHud {
enum class PaintRole { Other, Text, Shadow };

PaintRole CurrentPaintRole();

// Color cannot distinguish black text from a text's black shadow.
class PaintScope {
public:
    explicit PaintScope(PaintRole role);
    ~PaintScope();
    PaintScope(const PaintScope &) = delete;
    PaintScope &operator=(const PaintScope &) = delete;
private:
    PaintRole previous_;
};
}
