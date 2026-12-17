# Building and testing

You need CMake 3.21 or later and a C++20 compiler. The tests also need GoogleTest.

```bash
git clone --recursive https://github.com/doodlebold/doodleboldSAIPlugin
```

```bash
cmake -S . -B build
```

```bash
cmake --build build -j8
```

```bash
ctest --test-dir build
```

The plugin is `build/sai.so` (`build/Release/sai.dll` with Visual Studio). The release workflow builds and tests it on Linux and
on Windows with MSVC ([releasing.md](releasing.md)). The build is set up for macOS (`sai.dylib`) too, but hasn't been tried there.

- **Linux runtime.** The plugin carries the C++ runtime inside it when the system has its static library (Fedora:
  `libstdc++-static`). Without it, CMake says so and the plugin uses the system's `libstdc++.so` instead. Doodlebold's plugin
  helper has that loaded already, so it works either way. A plugin you hand to others should be built with the static library.
- **Windows runtime.** The build links the runtime statically. With vcpkg, GoogleTest comes from the `x64-windows-static`
  triplet to match.
- **The real plugin host.** `-DDOODLEBOLD_SOURCE_DIR=/path/to/doodlebold` also builds `doodlebold-plugin-host` from a
  Doodlebold checkout, without changing it. The tests then run the plugin inside that host, under its seccomp filter and
  memory limit (Linux only).
- **Private samples.** `-DSAI_PLUGIN_PRIVATE_SAMPLES=/path/to/folder` adds tests on `.sai` and `.sai2` files kept out of the
  repository: each must open, each `.sai2` is compared with the flattened picture SAI2 keeps in it, and each is fuzzed.
  Without it those tests are skipped.
