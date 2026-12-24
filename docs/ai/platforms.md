# Platforms

| Platform | Renderers | Engine library |
| --- | --- | --- |
| Linux | OpenGL, OpenGL ES, Vulkan | `libfervor.so`, `libopenal.so` |
| Windows | OpenGL, Vulkan | `fervor.dll`, `OpenAL32.dll` |
| macOS | Metal, OpenGL | `libfervor.dylib`, `libopenal.dylib` |
| Web | WebGL 2 | `libfervor.a` with its dependencies |

The macOS build needs macOS 12, like LOVE. The Objective-C code of LOVE is
compiled with automatic reference counting. Building needs the macOS 14 SDK or
newer, which does not change the versions of macOS that games run on.

OpenAL Soft is a separate shared library because of its LGPL license.

`cmake --install` creates a package that games use with `find_package(fervor)`
and `fervor_add_game`.

## Steam

The engine loads the library of the Steamworks SDK when the game first uses Steam
or networking. Building the engine does not need the SDK, which only Steam
partners can download. Games add the library from `redistributable_bin`, next to
the engine library or the executable:

| Platform | Library |
| --- | --- |
| Linux | `linux64/libsteam_api.so`, `linuxarm64/libsteam_api.so` |
| Windows | `win64/steam_api64.dll` |
| macOS | `osx/libsteam_api.dylib` |

`FERVOR_STEAMWORKS_DIR` can be set to the `sdk` directory. The library is then
copied next to the engine and is a part of the package. During development, a
file named `steam_appid.txt` with the ID of the game has to be in the working
directory.

`fervor::steam` has the functions that only exist on Steam, such as achievements,
stats and the overlay. `fervor::sessions` has lobbies and invitations.

`src/fervor/steam_api.h` declares the functions and structs that the engine uses.
The names of the interfaces in `steam_api.cpp` contain their versions, so a
library with other versions is not supported. They match version 1.65 of the SDK.
To update them, compare the declarations with `steam_api_flat.h` and
`steamnetworkingtypes.h`.

## Web

Build with Emscripten 4.0.22, for example `emcmake cmake -B build-web`. Games
must use a compatible Emscripten version, because the library is static.

- Assets are packaged into the page and mounted at `/assets`.
- `index.html?arg=a&arg=b` sets the arguments of the game.
- Saves are stored in IndexedDB. `cmake/web/pre.js` loads them before the game
  starts, and changes are stored automatically.
- `run` returns to the browser between frames, so the state of the engine is on
  the heap and code after `run` in `main` does not run at the usual time.
- Threads are off by default, since they need a page with the headers
  `Cross-Origin-Opener-Policy: same-origin` and
  `Cross-Origin-Embedder-Policy: require-corp`. `FERVOR_WEB_THREADS` turns them
  on. `thread::isSupported` tells whether they are available.
- WebGL 2 has no compute shaders, storage buffers or wireframe mode. It cannot
  map buffers, and does not signal fences until the game returns to the browser.

## Tests

- `ctest` runs one process per module and needs a display, such as Xvfb.
- `FERVOR_TEST_RENDERER` selects a renderer (`opengl`, `vulkan` or `metal`).
  `FERVOR_GRAPHICS_USE_OPENGLES=1` selects OpenGL ES.
- `FERVOR_TEST_HEADLESS=1` runs without a window. Only the modules that do not
  need one can be tested this way.
- `testing/web.py <directory>` runs the web build in headless Chromium.

## CI

`.github/workflows/main.yml` builds, tests and packages every platform. It only
uploads the packages as artifacts when the release workflow calls it.

- Linux is built in an Ubuntu 22.04 container, so that packages work on systems
  with glibc 2.35 or newer.
- Windows only tests the modules that do not need graphics, since the machines
  have no GPU. macOS also runs all tests with Metal on a virtual GPU, but these
  cannot fail the job.
- The macOS package is a universal binary. OpenAL Soft is built without SIMD in
  that case, because it checks for SSE and NEON once for both architectures.
- The `sanitizer` job runs all tests in a debug build with AddressSanitizer.

`.github/workflows/release.yml` is started manually. It runs the jobs of
`main.yml` and creates a GitHub release with the packages. The tag comes from
the project version in `CMakeLists.txt`, and the workflow fails if it already
exists.
