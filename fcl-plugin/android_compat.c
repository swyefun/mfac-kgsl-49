#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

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
