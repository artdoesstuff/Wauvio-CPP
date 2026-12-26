#pragma once

#include "gm_program_map.hpp"

#include <cmath>
#include <functional>
#include <unordered_map>

namespace wauvio {
    namespace midi {

        using InstrumentFactory = std::function<InstrumentPtr()>;

        /// Level of each built-in General MIDI sound in dB. Alone, every instrument plays about equally loud; in a mix a
        /// distorted guitar or a kick has to lead and a hi-hat to sit behind the snare. Measured against two General MIDI SoundFonts.
        inline float gm_level_db(int program) {
            static constexpr float db[128] = {
                -3.5f, -4.0f, -1.0f, -3.0f, 3.5f, 1.0f, 0.0f, -3.5f, 0.0f, 2.5f, 3.0f, 0.0f, 0.0f, -3.5f, 0.0f, -6.0f,
                2.5f, 3.0f, 4.0f, 2.5f, 3.5f, 2.5f, -1.5f, -1.5f, 1.0f, 0.0f, 3.5f, 0.0f, 1.0f, 6.5f, 8.0f, 7.0f,
                4.0f, 6.0f, 5.0f, 6.0f, 0.0f, -1.0f, -1.5f, 0.0f, 2.5f, 1.5f, 2.5f, 1.5f, 0.0f, 2.0f, 0.0f, -1.5f,
                0.0f, 0.0f, -2.0f, 0.0f, 1.0f, 0.0f, -2.0f, -3.0f, -4.0f, 0.0f, -2.0f, -3.0f, 0.0f, -3.5f, -3.0f, -3.5f,
                0.0f, 0.0f, -1.0f, -1.0f, 0.0f, -1.5f, 0.0f, 1.5f, 0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 2.5f, 0.0f, 3.0f,
                -2.5f, 0.0f, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f, 0.0f, 9.0f, 0.0f, -2.0f, 0.0f, -1.0f, -2.0f, 9.0f, 2.0f,
                9.0f, 9.0f, -3.5f, 9.0f, -2.0f, 1.0f, 1.5f, -3.5f, -3.5f, 0.0f, -5.0f, 0.0f, -1.5f, 0.0f, 2.0f, 2.0f,
                1.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f
            };
            return db[program & 0x7F];
        }

        inline float gm_percussion_level_db(int note) {   // notes 35 to 81
            static constexpr float db[47] = {
                3.5f, 3.5f, 1.0f, 2.0f, 4.0f, 2.0f, 4.0f, -7.0f, 4.0f, -7.0f, 4.0f, -7.0f, 4.0f, 4.0f, 1.5f, 4.0f,
                -3.0f, -1.5f, -4.0f, 0.0f, -4.0f, -2.0f, 1.5f, 0.0f, -3.5f, 0.0f, 2.5f, -3.5f, 1.5f, 5.0f, 3.0f, 5.0f,
                -1.0f, -1.0f, 0.0f, -4.5f, 5.5f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 6.0f, 3.0f, -1.5f, 0.0f
            };
            return note >= 35 && note <= 81 ? db[note - 35] : 0.0f;
        }

        inline InstrumentPtr at_level(InstrumentPtr instrument, float db) {
            if (instrument && db != 0.0f) instrument->gain *= static_cast<float>(std::pow(10.0, db / 20.0));
            return instrument;
        }

        struct BankProgram {
            int bank_msb = 0;
            int bank_lsb = 0;
            int program  = 0;

            bool operator==(const BankProgram& o) const noexcept {
                return bank_msb == o.bank_msb && bank_lsb == o.bank_lsb && program == o.program;
            }
        };

        struct BankProgramHash {
            size_t operator()(const BankProgram& b) const noexcept {
                return (static_cast<size_t>(b.bank_msb) << 16) ^ (static_cast<size_t>(b.bank_lsb) << 8) ^
                       static_cast<size_t>(b.program);
            }
        };

        using IBankProvider = wauvio::music::IBankProvider;

        class InstrumentResolver {
        public:
            void override_channel(int channel, InstrumentFactory factory) {
                channel_overrides_[channel] = std::move(factory);
            }

            void override_program(int program, InstrumentFactory factory) {
                program_overrides_[program] = std::move(factory);
            }

            void override_bank_program(int bank_msb, int bank_lsb, int program, InstrumentFactory factory) {
                bank_program_overrides_[BankProgram{bank_msb, bank_lsb, program}] = std::move(factory);
            }

            void override_percussion_note(int note, InstrumentFactory factory) {
                percussion_overrides_[note] = std::move(factory);
            }

            /// Mix the built-in sounds by the General MIDI level tables above (default). Sounds of your own are never changed.
            void set_balance(bool on) { balance_ = on; }
            bool balance() const noexcept { return balance_; }

            void clear_overrides() {
                channel_overrides_.clear();
                program_overrides_.clear();
                bank_program_overrides_.clear();
                percussion_overrides_.clear();
            }

            void set_bank_provider(std::shared_ptr<IBankProvider> provider) { bank_provider_ = std::move(provider); }
            std::shared_ptr<IBankProvider> bank_provider() const { return bank_provider_; }

            InstrumentPtr resolve_melodic(int channel, int program, int bank_msb = 0, int bank_lsb = 0) const {
                auto cit = channel_overrides_.find(channel);
                if (cit != channel_overrides_.end()) return cit->second();

                auto bit = bank_program_overrides_.find(BankProgram{bank_msb, bank_lsb, program});
                if (bit != bank_program_overrides_.end()) return bit->second();

                if (bank_provider_ && bank_provider_->has_preset(bank_msb, bank_lsb, program))
                    return bank_provider_->create_instrument(bank_msb, bank_lsb, program);

                auto pit = program_overrides_.find(program);
                if (pit != program_overrides_.end()) return pit->second();

                return at_level(make_gm_instrument(program), balance_ ? gm_level_db(program) : 0.0f);
            }

            InstrumentPtr resolve_percussion(int channel, int gm_note, int bank_msb = 0, int bank_lsb = 0) const {
                auto cit = channel_overrides_.find(channel);
                if (cit != channel_overrides_.end()) return cit->second();

                if (bank_provider_ && bank_provider_->has_percussion_preset(bank_msb, bank_lsb, gm_note))
                    return bank_provider_->create_percussion_instrument(bank_msb, bank_lsb, gm_note);

                auto nit = percussion_overrides_.find(gm_note);
                if (nit != percussion_overrides_.end()) return nit->second();
                return at_level(make_gm_percussion_instrument(gm_note), balance_ ? gm_percussion_level_db(gm_note) : 0.0f);
            }

            static bool is_percussion_channel(int channel) noexcept { return channel == 9; }

        private:
            bool balance_ = true;
            std::unordered_map<int, InstrumentFactory> channel_overrides_;
            std::unordered_map<int, InstrumentFactory> program_overrides_;
            std::unordered_map<BankProgram, InstrumentFactory, BankProgramHash> bank_program_overrides_;
            std::unordered_map<int, InstrumentFactory> percussion_overrides_;
            std::shared_ptr<IBankProvider> bank_provider_;
        };

    }
}