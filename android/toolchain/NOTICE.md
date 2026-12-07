# Module toolchain

The APK carries the compiler that builds effect blocks on the device:

- **clang 21.1.8** and **lld 21.1.8**, from the Termux `clang`, `lld`, `libllvm` and dependency packages
  (`https://packages.termux.dev/apt/termux-main/`, aarch64 and x86_64). The drivers are packaged as
  `jniLibs/<abi>/libclang.so` and `libld.lld.so`; `libLLVM.so`, `libclang-cpp.so`, `libc++_shared.so` and
  the other libraries they load are beside them. The versioned libraries the loader asks for by soname
  (`libxml2.so.16`, `libz.so.1`, `libzstd.so.1`) travel in `assets/toolchain/lib/<abi>/` because an APK
  native library must be named `lib*.so`.
- The builtin headers clang needs with `-nostdlibinc` (`stddef.h`, `stdint.h` and their `__stddef_*`
  includes) are in `assets/toolchain/clang/include/`.
- The SDK sources, headers and `wvfx.ld` come from this repository's `src/sdk` (synced into the APK assets by
  the `syncSdk` Gradle task).

Licences: LLVM/clang/lld and compiler-rt are Apache-2.0 WITH LLVM-exception; libc++ is Apache-2.0 WITH
LLVM-exception; libxml2 is MIT; zlib is zlib; zstd is BSD-3-Clause; ncurses is MIT-like; libiconv is LGPL
(dynamically linked, unmodified). The full texts are in the Termux packages under
`/data/data/com.termux/files/usr/share/doc/` and in the upstream projects.

The Clone converter (`libclonefit.so`) is built from this repository's `tools/clonefit` and
`third_party/nam` with the Android NDK, in `jniLibs/<abi>/libclonefit.so` (see its own licences).
