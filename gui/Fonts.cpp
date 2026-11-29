#include "Banks.hpp"

#include <cstddef>

namespace ambience
{

namespace
{
#include "fonts_Regular.inc"
#include "fonts_Bold.inc"
}

void loadGuiFonts (Gfx& g)
{
    g.setFontData (0, kFontRegular, kFontRegularSize);
    g.setFontData (1, kFontBold, kFontBoldSize);
}

}
