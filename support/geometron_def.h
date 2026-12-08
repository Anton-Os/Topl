#ifndef GEOMETRON_DEF_H
#define GEOMETRON_DEF_H

// Read ahead of every C++ source that Topl builds, scripts/internalTargets.cmake passes it as a forced include.
// Geometron headers change with definitions from Topl, so every source has to see the same ones before any Geometron header:
// - support_def.h defines TOPL_ENABLE_TEXTURES and GEO_ENABLE_PHYSICS, checked by Geo_Actor and the constructs
// - Controls.hpp defines CONTROLS_H, which gives Geo_Actor its picking callback, so the class has one layout everywhere

#include "support_def.h"
#include "Controls.hpp"

#endif
