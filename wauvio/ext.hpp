#pragma once

#include "../wauvio.hpp"

#include "ext/core/core.hpp"
#include "ext/samples/sampling.hpp"
#include "ext/samples/sampler.hpp"
#include "ext/core/model_instruments.hpp"
#include "ext/core/render.hpp"
#include "ext/core/instrument_registry.hpp"

#ifndef WAUVIO_NO_BUILTIN_INSTRUMENTS
#  include "ext/instruments/keyboards/keyboards.hpp"
#  include "ext/instruments/keyboards/keyboards_extra.hpp"
#  include "ext/instruments/strings/strings.hpp"
#  include "ext/instruments/strings/strings_extra.hpp"
#  include "ext/instruments/guitars/guitars.hpp"
#  include "ext/instruments/guitars/plucked_extra.hpp"
#  include "ext/instruments/woodwinds/woodwinds.hpp"
#  include "ext/instruments/woodwinds/saxophones.hpp"
#  include "ext/instruments/woodwinds/woodwinds_extra.hpp"
#  include "ext/instruments/brass/brass.hpp"
#  include "ext/instruments/brass/brass_extra.hpp"
#  include "ext/instruments/world/world.hpp"
#  include "ext/instruments/world/world_extra.hpp"
#  include "ext/instruments/percussion/orchestral.hpp"
#  include "ext/instruments/percussion/latin.hpp"
#  include "ext/instruments/percussion/tuned.hpp"
#  include "ext/instruments/percussion/kits.hpp"
#  include "ext/instruments/percussion/kits_extra.hpp"
#  include "ext/instruments/percussion/percussion_extra.hpp"
#  include "ext/instruments/vocals/vocals.hpp"
#  include "ext/instruments/experimental/experimental.hpp"
#  include "ext/instruments/synthesized/synths.hpp"
#  include "ext/instruments/synthesized/synths_extra.hpp"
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

#include "ext/watermark.hpp"
#include "ext/files.hpp"
