#pragma once

#include "../wauvio.hpp"

#include "sfx/core/sfx_common.hpp"
#include "sfx/core/sfx_traj.hpp"
#include "sfx/core/sfx_params.hpp"
#include "sfx/core/sfx_recipe.hpp"
#include "sfx/core/sfx_helpers.hpp"

#include "sfx/render/sources.hpp"
#include "sfx/render/processors.hpp"
#include "sfx/render/engine.hpp"

#include "sfx/presets/registry.hpp"
#include "sfx/layers/layered.hpp"

#ifndef WAUVIO_NO_BUILTIN_SFX
#  include "sfx/presets/builtin.hpp"
#else
namespace wauvio {
    namespace sfx {
        inline const Registry& builtin_registry() {
            static const Registry empty;
            return empty;
        }
    }
}
#endif

#include "sfx/presets/wsfx_format.hpp"
