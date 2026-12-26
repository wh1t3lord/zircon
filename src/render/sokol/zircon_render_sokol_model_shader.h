#pragma once

// Slang model_static vertex + editor_csg fragment: the same forward-Phong
// fallback used by the original passes, without the Z24 cluster/shadow inputs.
#include "zircon_render_sokol_model_vs_blob.inc"
#include "zircon_render_sokol_phong_fragment.h"
