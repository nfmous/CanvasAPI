// One place for the version. CANVASAPI_DEV is set by "build.cmd dev" only.
#pragma once
#define CANVASAPI_VERSION "1.0.0"
#ifdef CANVASAPI_DEV
constexpr bool Dev = true; // also measures its own cost and logs what it moves
#define CANVASAPI_VERSION_TEXT CANVASAPI_VERSION "-dev"
#else
constexpr bool Dev = false;
#define CANVASAPI_VERSION_TEXT CANVASAPI_VERSION
#endif
