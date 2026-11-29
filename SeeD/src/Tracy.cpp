// The Tracy client, compiled on its own and without /GL: MSVC 19.52 LTCG hits an internal compiler
// error in TracySystem.cpp (GetThreadNameData) when it is its own object. Same defines as ThirdParty.h.
#ifndef SEED_DEPLOY
#define TRACY_ENABLE
#endif
#define TRACY_ON_DEMAND
#define TRACY_NO_SYSTEM_TRACING
#include "../../Third/tracy-master/public/TracyClient.cpp"
