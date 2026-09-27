#include "palettecolor.h"

#include <cassert>
#include <cmath>

int main()
{
    const QColor mixedCase = XmbPaletteColor::fromHexRgb(QStringLiteral("#12a0Ff"));
    assert(mixedCase.isValid());
    assert(mixedCase.red() == 18);
    assert(mixedCase.green() == 160);
    assert(mixedCase.blue() == 255);

    const QVector3D vector = XmbPaletteColor::toVector3D(QStringLiteral("#010203"));
    assert(std::abs(vector.x() - 1.0f / 255.0f) < 0.0001f);
    assert(std::abs(vector.y() - 2.0f / 255.0f) < 0.0001f);
    assert(std::abs(vector.z() - 3.0f / 255.0f) < 0.0001f);

    for (const QString &invalid : {
             QStringLiteral("#FFF"), QStringLiteral("#11223344"),
             QStringLiteral("112233"), QStringLiteral("#12G45Z")}) {
        assert(!XmbPaletteColor::isHexRgb(invalid));
        assert(XmbPaletteColor::fromHexRgb(invalid) == QColor(255, 255, 255));
    }
}
