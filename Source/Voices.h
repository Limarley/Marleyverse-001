// The built-in sounds: 32 original voices, or the DX7 cartridges in private builds that have FactoryVoices.h.
#pragma once
#if __has_include("FactoryVoices.h") && ! defined (MV_ORIGINAL_VOICES)
 #include "FactoryVoices.h"
namespace dx7 { inline constexpr const uint8_t* kBuiltInVoices = kFactoryVoices; inline constexpr int kNumBanks = 8; }
#else
 #include "DreamVoices.h"
namespace dx7 { inline constexpr const uint8_t* kBuiltInVoices = kDreamVoices; inline constexpr int kNumBanks = 1; }
#endif
