// One place for the version. CANVASAPI_DEV is for development builds only.
#pragma once
#define CANVASAPI_VERSION "1.1.1"
#define CANVASAPI_HOME "https://github.com/nfmous/CanvasAPI"
#ifdef CANVASAPI_DEV
constexpr bool Dev = true; // also measures its own cost and logs what it moves
#define CANVASAPI_VERSION_TEXT CANVASAPI_VERSION "-dev"
#else
constexpr bool Dev = false;
#define CANVASAPI_VERSION_TEXT CANVASAPI_VERSION
#endif
