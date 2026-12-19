if with_android_stub
  stub_libs = []
  lib_names = ['hardware', 'log', 'nativewindow', 'sync']

  if with_libbacktrace
    lib_names += ['backtrace']
  endif

  foreach lib : lib_names
    if lib == 'hardware'
      # Link the hardware stub statically: libhardware.so is a private platform
      # library and is not loadable from an Android app namespace. The stub is
      # self-contained (returns -ENOENT), so no runtime dependency is needed.
      stub_libs += static_library(
        'hardware_stub',
        files(lib + '_stub.cpp'),
        include_directories : inc_include,
      )
    else
      stub_libs += shared_library(
        lib,
        files(lib + '_stub.cpp'),
        include_directories : inc_include,
        install : false,
      )
    endif
  endforeach

  dep_android = declare_dependency(
    link_with : stub_libs,
  )
endif
