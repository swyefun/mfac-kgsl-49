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

/* Use an asm label: NDK r27 system headers also declare this as a static
 * inline function, which would clash with the C identifier below. */
extern int fclfd_android_get_device_api_level(void) __asm__("android_get_device_api_level");
__attribute__((visibility("default"), used))
int fclfd_android_get_device_api_level(void)
{
    char value[92] = {0};
    int api = 0;

    if (__system_property_get("ro.build.version.sdk", value) < 1)
        return 27;
    for (char *p = value; *p >= '0' && *p <= '9'; p++)
        api = api * 10 + (*p - '0');
    return api > 0 ? api : 27;
}

/*
 * Android app namespaces cannot dlopen private platform libraries such as
 * libhardware.so (it is not in public.libraries.txt).  Mesa's libEGL only
 * calls hw_get_module() for optional vendor gralloc backends; returning an
 * error here makes Mesa fall through to its built-in ANativeWindow fallback
 * gralloc, which is enough when buffers arrive through ANativeWindow.
 *
 * This stub lets us drop the DT_NEEDED on libhardware.so from libEGL.
 */
struct hw_module_t;
__attribute__((visibility("default"), used))
int hw_get_module(const char *id, const struct hw_module_t **module)
{
    (void)id;
    if (module)
        *module = 0;
    return -2; /* -ENOENT */
}

/*
 * Self-diagnosis: FCL's FCLBridge_dlopen hides the real bionic dlopen error on
 * Android 8.1 behind a stale "undefined symbol: android_get_device_api_level"
 * dlerror (its escape-namespace fallback calls is_android_6_or_lower(), whose
 * dlsym(libc,"android_get_device_api_level") fails on API 27 and overwrites
 * dlerror).  libkgslcompat is dlopen'ed first by the plugin config, so from a
 * constructor we try loading the remaining plugin libraries ourselves and
 * record the *real* dlerror to logcat and /sdcard/FCL/fclfd_diag.txt.
 * Loading them here also makes FCL's subsequent dlopen() calls hit the
 * already-loaded libraries by path/SONAME.
 */
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern int __android_log_print(int prio, const char *tag, const char *fmt, ...);
#define FCLFD_LOG_TAG "FCLFD"

static void fclfd_log_line(FILE *f, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(4 /* ANDROID_LOG_INFO */, FCLFD_LOG_TAG, "%s", buf);
    fprintf(stderr, "FCLFD: %s\n", buf);
    if (f) {
        fprintf(f, "%s\n", buf);
        fflush(f);
    }
}

__attribute__((constructor))
static void fclfd_diag_ctor(void)
{
    Dl_info info;
    char dir[768];
    char path[1024];
    FILE *f = NULL;
    const char *libs[] = {
        "libgallium_dri.so",
        "libEGL_fclfd.so",
        "libGLESv2_fclfd.so",
    };
    size_t i;
    const char *slash;

    if (!dladdr((void *)&fclfd_diag_ctor, &info) || !info.dli_fname)
        return;
    snprintf(dir, sizeof(dir), "%s", info.dli_fname);
    slash = strrchr(dir, '/');
    if (!slash)
        return;
    dir[slash - dir] = '\0';

    f = fopen("/storage/emulated/0/FCL/fclfd_diag.txt", "w");
    if (!f)
        f = fopen("/sdcard/fclfd_diag.txt", "w");

    fclfd_log_line(f, "compat loaded from %s", info.dli_fname);
    for (i = 0; i < sizeof(libs) / sizeof(libs[0]); i++) {
        void *h;
        const char *err;
        snprintf(path, sizeof(path), "%s/%s", dir, libs[i]);
        dlerror();
        h = dlopen(path, RTLD_GLOBAL | RTLD_LAZY);
        err = dlerror();
        if (h)
            fclfd_log_line(f, "dlopen %s -> %p OK", libs[i], h);
        else
            fclfd_log_line(f, "dlopen %s -> FAILED: %s", libs[i], err ? err : "(null)");
    }
    if (f)
        fclose(f);
}
