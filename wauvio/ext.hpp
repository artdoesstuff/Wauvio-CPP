#pragma once

#include "../wauvio.hpp"

#include "ext/core/core.hpp"
#include "ext/samples/sampling.hpp"
#include "ext/samples/sampler.hpp"
#include "ext/core/model_instruments.hpp"
#include "ext/core/render.hpp"
#include "ext/core/instrument_registry.hpp"

#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
#  include "ext/core/builtin_registry.hpp"
#endif

#include "ext/presets/winst_format.hpp"

#include "ext/genre/genre_types.hpp"
#include "ext/genre/genre_apply.hpp"
#ifndef WAUVIO_NO_BUILTIN_GENRES
#  include "ext/genre/genre_presets.hpp"
#  include "ext/genre/genre_presets_extra.hpp"
#endif
#include "ext/genre/genre_blend.hpp"
#include "ext/genre/genre_registry.hpp"
#include "ext/genre/wgp_format.hpp"

#include "core/watermark.hpp"
#include "ext/files.hpp"
