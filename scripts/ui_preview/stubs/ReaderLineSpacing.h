#pragma once
#include <I18n.h>
// The firmware header would include src/CrossPointSettings.h, which lies next to it.
inline constexpr StrId LINE_SPACING_IDS[] = {
    StrId::STR_SPACING_0_PERCENT,       StrId::STR_SPACING_PLUS_10_PERCENT, StrId::STR_SPACING_PLUS_20_PERCENT_DEFAULT,
    StrId::STR_SPACING_PLUS_30_PERCENT, StrId::STR_SPACING_PLUS_45_PERCENT, StrId::STR_SPACING_PLUS_60_PERCENT,
    StrId::STR_SPACING_PLUS_75_PERCENT};
