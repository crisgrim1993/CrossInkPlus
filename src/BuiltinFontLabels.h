#pragma once

#include <I18n.h>

#include <array>

#include "CrossPointSettings.h"

// Names of the built-in reading fonts, in FONT_FAMILY order. Every font picker
// lists these first, then SD card families.
inline constexpr std::array<StrId, CrossPointSettings::BUILTIN_FONT_COUNT> BUILTIN_FONT_LABELS = {
#if CROSSINK_SCALABLE_FONTS
    StrId::STR_LEXEND_DECA, StrId::STR_BITTER
#else
    StrId::STR_BITTER
#endif
};
