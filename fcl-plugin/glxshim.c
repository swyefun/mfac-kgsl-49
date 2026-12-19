#define _GNU_SOURCE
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
    if (dladdr((void *)&resolve_egl_getproc, &info) && info.dli_fname) {
        char path[1024];
        size_t len = strlen(info.dli_fname);
        if (len + 1 < sizeof(path)) {
            memcpy(path, info.dli_fname, len + 1);
            char *slash = strrchr(path, '/');
            if (slash) {
                static const char libname[] = "libEGL.so";
                if ((size_t)(slash + 1 - path) + sizeof(libname) <= sizeof(path)) {
                    memcpy(slash + 1, libname, sizeof(libname));
                    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
                    if (h)
                        g_egl_getproc = (getproc_t)dlsym(h, "eglGetProcAddress");
                }
            }
        }
    }
    if (!g_egl_getproc) {
        void *h = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL);
        if (h)
            g_egl_getproc = (getproc_t)dlsym(h, "eglGetProcAddress");
    }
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
