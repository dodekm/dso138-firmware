#pragma once

#include <QColor>
#include <QIcon>

namespace dso::studio
{
inline constexpr QColor canvas{13, 17, 20};
inline constexpr QColor grid{50, 59, 65};
inline constexpr QColor minorGrid{28, 35, 40};
inline constexpr QColor muted{162, 175, 184};
inline constexpr QColor signal{255, 207, 87};
inline constexpr QColor mint{92, 223, 195};
inline constexpr QColor cursor{179, 166, 255};

enum class Symbol
{
    Scope, Refresh, Play, Stop, Single, Repeat, Download, Cancel, Fit, Cursors, Freeze,
    Waveform, Spectrum
};

QIcon icon(Symbol symbol);
double gridStep(double range, int target);
} // namespace dso::studio
