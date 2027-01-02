/* renderer entry point: vulkan on android. */
#define RGB(r,g,b) ((uint32_t)(r)<<16 | (uint32_t)(g)<<8 | (uint32_t)(b))
#include "engine/graphics/types.inc"
#include "engine/graphics/geometry.inc"
#include "engine/graphics/text.inc"
#include "engine/graphics/vulkan_backend.inc"
#include "engine/graphics/fx_filters.inc"
#include "engine/graphics/autoscale.inc"
#include "engine/graphics/asset_pack.inc"
#include "engine/graphics/lifecycle.inc"
#include "engine/graphics/text_rainbow.inc"
#include "engine/graphics/tex_round.inc"
#include "engine/graphics/frame_lifecycle.inc"
#include "engine/graphics/fallback_screen.inc"
