#pragma once
#define TARGET_OS_MAC 1
#define TARGET_OS_SIMULATOR 0
#if __is_target_os(tvos)
#define TARGET_OS_TV 1
#define TARGET_OS_IOS 0
#define TARGET_OS_IPHONE 1
#define TARGET_OS_OSX 0
#elif __is_target_os(ios)
#define TARGET_OS_TV 0
#define TARGET_OS_IOS 1
#define TARGET_OS_IPHONE 1
#define TARGET_OS_OSX 0
#else
#define TARGET_OS_TV 0
#define TARGET_OS_IOS 0
#define TARGET_OS_IPHONE 0
#define TARGET_OS_OSX 1
#endif
