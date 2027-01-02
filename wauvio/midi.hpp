#pragma once

#include "../wauvio.hpp"
#include "ext.hpp"

#include "midi/core.hpp"
#include "midi/live/live_input.hpp"

#include "midi/resolution/gm_program_map.hpp"
#include "midi/resolution/instrument_resolver.hpp"

#include "midi/track/midi_music.hpp"
#include "midi/genre/genre_midi.hpp"
#ifndef WAUVIO_NO_BUILTIN_GENRES
#  include "midi/genre/genre_midi_presets.hpp"
#  include "midi/genre/genre_midi_presets_extra.hpp"
#endif
#include "midi/genre/genre_midi_registry.hpp"
#include "midi/genre/wmgp_format.hpp"
#include "midi/track/loader.hpp"
#include "midi/track/render.hpp"
#include "midi/track/midi_writer.hpp"

#include "midi/playback.hpp"
