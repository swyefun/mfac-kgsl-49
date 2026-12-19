# mfac-kgsl-49

Mesa 27.0.0-devel snapshot from
[lfdevs/mesa-for-android-container](https://github.com/lfdevs/mesa-for-android-container)
(`dev/adreno-main`, commit `c49a072`) with one extra userspace patch:

- `src/freedreno/drm/kgsl/kgsl_bo.c`: `dma_heap_alloc()` falls back to the
  **Linux 4.9 legacy ION uapi** when `/dev/dma_heap/system` is absent
  (32-byte `struct ion_allocation_data { len, align, heap_id_mask, flags, handle }`
  → `ION_IOC_SHARE` → dma-buf fd → `ION_IOC_FREE`). This is what the stock
  Mesa package lacks on 4.9 vendor kernels (msm8937 / vivo Y93 / Adreno 505),
  where the 24-byte new-style `ION_IOC_ALLOC` (`0xc0184900`) returns `-ENOTTY`.
  Also adds a missing NULL check after `fd_bo_from_handle()`.

Verified on device with `kgsl_probe_49`: KGSL 3.14 (drv 3.14 / dev 3.1) +
legacy ION + 32-byte `kgsl_gpuobj_import` chain is fully working.

## CI

`.github/workflows/build-debian13-arm64.yml` builds on `ubuntu-24.04-arm`
inside a `debian:trixie` (Debian 13) arm64 container with:

```
-Dfreedreno-kmds=kgsl -Dgallium-drivers=freedreno -Dvulkan-drivers=
-Dplatforms=x11 -Dglx=dri -Degl=enabled -Dgles2=enabled -Dopengl=true
-Dgbm=disabled -Dglvnd=disabled -Dllvm=disabled -Dzstd=disabled
```

Artifact: `mesa-kgsl-4.9-debian13-arm64.tar.gz` (paths relative to `/usr/local`).

## Use inside a Debian 13 arm64 chroot

```sh
tar -xzf mesa-kgsl-4.9-debian13-arm64.tar.gz -C /          # into the chroot
export LD_LIBRARY_PATH=/usr/local/lib/aarch64-linux-gnu
export MESA_LOADER_DRIVER_OVERRIDE=kgsl
export EGL_PLATFORM=surfaceless      # or DISPLAY=:0 for X11/Xvfb/Termux:X11
es2_info                             # expect GL_RENDERER -> FD505
```

Notes:
- Gallium drivers: freedreno (KGSL, a5xx) + llvmpipe (software fallback, so
  KWin/X11 can fall back instead of failing). No Turnip/Vulkan/Zink.
- Freedreno KGSL backend includes lfdevs KGSL-EGLDevice support
  (EGL_EXT_platform_device enumerates /dev/kgsl-3d0) and X11 DRI3 Present
  wait-fence bridge.
- `dri/freedreno_dri.so` is under `/usr/local/lib/aarch64-linux-gnu/dri/`.
- Runtime deps (all standard Debian 13 packages): `libdrm2 libexpat1 zlib1g
  libstdc++6 libgcc-s1 libx11-6 libx11-xcb1 libxcb1 libxcb-randr0
  libxcb-xfixes0 libxcb-shm0 libxcb-dri3-0 libxcb-present0 libxcb-sync1`.
  (`libEGL` links X11 because the build enables the x11 platform; the
  surfaceless/device EGL platforms are included in the same library.)
- `--wrap-mode=nofallback` keeps meson from pulling libxml2/libarchive wrap
  subprojects (freedreno decode tools are not needed).
- Use `DMD_VA_LOG=1 MESA_DEBUG=1` for ioctl-level logs if loading fails.