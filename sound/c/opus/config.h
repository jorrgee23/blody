#ifndef BLODY_OPUS_CONFIG_H
#define BLODY_OPUS_CONFIG_H

#define OPUS_BUILD 1
#define PACKAGE_VERSION "1.5.2"
#define HAVE_LRINTF 1
#define HAVE_LRINT 1

#ifdef _WIN32
#include <malloc.h>
#define USE_ALLOCA 1
#else
#define VAR_ARRAYS 1
#endif

#endif
