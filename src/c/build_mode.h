#pragma once

// The watchface and the watch app are the same code. app/build.sh adds app_mode.h, which sets LL_APP to 1:
// screens stay open, touch works, and the buttons step through the screens.
#if __has_include("app_mode.h")
#include "app_mode.h"
#endif
#ifndef LL_APP
#define LL_APP 0
#endif
