#include <hardware/hardware.h>

#include <stddef.h>

extern "C" {

/*
 * Android app namespaces cannot dlopen the private system libhardware.so, so
 * Mesa is built with -Dandroid-stub=true and links this stub statically into
 * the libraries that call hw_get_module().  Returning -ENOENT makes Mesa's
 * u_gralloc_create(U_GRALLOC_TYPE_AUTO) skip CROS/LIBDRM/QCOM and use its
 * built-in ANativeWindow fallback, which is sufficient for GL buffers that
 * arrive as ANativeWindowBuffer (non-YUV, dma-buf fd from native_handle).
 */
int hw_get_module(const char *id, const struct hw_module_t **module)
{
   (void)id;
   if (module != NULL)
      *module = NULL;
   return -2; /* -ENOENT */
}

}
