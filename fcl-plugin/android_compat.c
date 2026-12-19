/*
 * Compatibility export for older Android releases.
 *
 * android_get_device_api_level() is only exported by bionic from Android 10
 * (API 29) onwards.  Some of the libraries involved in the FCL launch path
 * reference it directly, so provide an implementation that reads the SDK
 * level from the system property when the preloaded library does not have
 * it.  Loaded first via dlopenLibPaths with RTLD_GLOBAL by FCL.
 */
#include <stdlib.h>
#include <sys/system_properties.h>

__attribute__((visibility("default"), used))
int android_get_device_api_level(void)
{
    char value[PROP_VALUE_MAX];
    int len = __system_property_get("ro.build.version.sdk", value);
    if (len > 0)
        return atoi(value);
    return 27;
}
