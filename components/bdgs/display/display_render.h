#pragma once

#include <Adafruit_GFX.h>
#include "display_model.h"

namespace flat {

void renderDisplay(Adafruit_GFX& gfx, const Snapshot& snapshot, const Layout& layout);

}  // namespace flat
