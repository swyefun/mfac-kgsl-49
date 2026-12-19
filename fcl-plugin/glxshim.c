#define _GNU_SOURCE
#include <android/log.h>
#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

typedef void *(*getproc_t)(const char *);

static getproc_t g_egl_getproc;

static getproc_t resolve_egl_getproc(void)
{
    if (g_egl_getproc)
        return g_egl_getproc;

    Dl_info info;
    if (!dladdr((void *)&resolve_egl_getproc, &info) || !info.dli_fname) {
        __android_log_print(ANDROID_LOG_ERROR, "glxshim",
                            "dladdr failed: %s", dlerror());
        return NULL;
    }

    char path[1024];
    size_t len = strlen(info.dli_fname);
    if (len + 1 >= sizeof(path)) {
        __android_log_print(ANDROID_LOG_ERROR, "glxshim",
                            "plugin path too long: %s", info.dli_fname);
        return NULL;
    }
    memcpy(path, info.dli_fname, len + 1);
    char *slash = strrchr(path, '/');
    if (!slash) {
        __android_log_print(ANDROID_LOG_ERROR, "glxshim",
                            "plugin path has no slash: %s", info.dli_fname);
        return NULL;
    }
    static const char libname[] = "libEGL_fclfd.so";
    if ((size_t)(slash + 1 - path) + sizeof(libname) > sizeof(path)) {
        __android_log_print(ANDROID_LOG_ERROR, "glxshim",
                            "sibling path too long: %s", info.dli_fname);
        return NULL;
    }
    memcpy(slash + 1, libname, sizeof(libname));

    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) {
        /* Deliberately do NOT fall back to the system libEGL.so here: that
         * silently runs the app on the Adreno blob instead of Mesa. */
        __android_log_print(ANDROID_LOG_ERROR, "glxshim",
                            "dlopen(%s) failed: %s", path, dlerror());
        return NULL;
    }
    g_egl_getproc = (getproc_t)dlsym(h, "eglGetProcAddress");
    if (!g_egl_getproc)
        __android_log_print(ANDROID_LOG_ERROR, "glxshim",
                            "dlsym(eglGetProcAddress) failed: %s", dlerror());
    else
        __android_log_print(ANDROID_LOG_INFO, "glxshim",
                            "loaded %s, eglGetProcAddress=%p", path, g_egl_getproc);
    return g_egl_getproc;
}

__attribute__((used)) void *glXGetProcAddress(const char *name)
{
    getproc_t f = resolve_egl_getproc();
    return f ? f(name) : NULL;
}

__attribute__((used)) void *glXGetProcAddressARB(const char *name)
{
    return glXGetProcAddress(name);
}
