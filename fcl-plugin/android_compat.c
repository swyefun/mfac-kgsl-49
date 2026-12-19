/*
 * Compatibility export for older Android releases.
 *
 * On Android 10+ (API 29) bionic exports android_get_device_api_level().
 * NDK r27 provides an inline version for older API levels when using
 * <android/api-level.h>, but libraries built with a newer API level can
 * still carry an undefined dynamic reference to it.  Preloaded with
 * RTLD_GLOBAL by FCL before Mesa's libEGL.so, this shared object provides
 * an out-of-line export without pulling in the bionic inline header.
 */
extern int __system_property_get(const char *name, char *value);

__attribute__((visibility("default"), used))
int android_get_device_api_level(void)
{
    char value[92] = {0};
    int api = 0;

    if (__system_property_get("ro.build.version.sdk", value) < 1)
        return 27;
    for (char *p = value; *p >= '0' && *p <= '9'; p++)
        api = api * 10 + (*p - '0');
    return api > 0 ? api : 27;
}
