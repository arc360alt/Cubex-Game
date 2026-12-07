/**
    Entry point for cross compilation.

    This is ugly, yes. But it will change in the "half near" future
    to a more correct system of solving the cross-platform entry
    point "problem" */

#define _SECURE_SCL 0

#if defined(WIN32) && defined(_MSC_VER)
	#include "vld.h"
#endif

#include "platform/log.h"

#ifdef WIN32
#endif
#ifdef ANDROID
#endif


#include "NinecraftApp.h"
#define MAIN_CLASS NinecraftApp

#if defined(_WIN32) && !defined(LINUX)
	#include "main_win32.h"
#endif
#ifdef ANDROID
    #ifdef PRE_ANDROID23
        #include "main_android_java.h"
    #else
        #include "main_android.h"
    #endif
#endif

#ifdef RPI
    #include "main_rpi.h"
#endif

#ifdef MACOS
    #include "main_macos.h"
#endif

#ifdef LINUX
    #include "main_linux.h"
#endif


