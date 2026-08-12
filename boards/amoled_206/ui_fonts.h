#pragma once

#include "Arduino_GFX_Library.h"

// Board-local font palette for the amoled_206 visual pilot.
// The GFX Library for Arduino package ships these fontconvert-generated
// GFXfont headers as examples; including them here keeps the app free of
// LittleFS/SPIFFS/SD runtime font loading.
#include "../../.pio/libdeps/amoled_206/GFX Library for Arduino/examples/HelloWorldGfxfont/FreeMono8pt7b.h"
#include "../../.pio/libdeps/amoled_206/GFX Library for Arduino/examples/HelloWorldGfxfont/FreeSansBold10pt7b.h"

namespace amoled_ui {

static const GFXfont* const FONT_BODY = &FreeMono8pt7b;
static const GFXfont* const FONT_TITLE = &FreeSansBold10pt7b;
static const GFXfont* const FONT_NUMERIC = &FreeMono8pt7b;

}  // namespace amoled_ui
