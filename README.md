# Fervor Game Engine

Fervor is an advanced C++ game engine built on top of LOVE. The source code for
LOVE has been adapted so that it can be used as a C++ library to write games.
This provides LOVE's advanced, battle-tested, and performant renderer and
additional facilities without the performance overheads and engineering
problems of using Lua.

In my opinion, LOVE is close to the best game engine out there, but I would
rather my games be written in C++ than Lua for performance reasons and for
static typing.

The game engine is primarily meant to be used by AI agents to write games. It's
perfectly usable by humans too, but documentation for humans is sparse.

# Features

* First-class platform support for macOS, Linux, Windows, and web browsers.

* The LOVE 12 renderer built on SDL3, with support for Vulkan, Metal, and
  OpenGL. It supports one portable shading language used across those backends,
  including compute shaders.

* Built-in features from LOVE: 2D physics (Box2D), save directories, gamepad
  input, audio, and all the things LOVE has provided for professional games for
  nearly 2 decades.

* Additional extensions to LOVE: built-in online networking, Steamworks
  integration, 3D physics, and first-class web browser support.

Support for iOS, Android, and Nintendo Switch may be added in the future.

# Usage

Fervor is provided as a prebuilt library for the supported platforms. Download
it and link it with your game for each target platform, and you're ready to
ship! You can of course also build from source.
