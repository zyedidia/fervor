# Architecture

Fervor is a C++17 game engine library built on the engine code of LOVE 12. Lua
is removed, and a C++ API takes the place of the Lua API.

| Path | Contents |
| --- | --- |
| `include/fervor/` | The public API. Depends only on the standard library. |
| `src/fervor/` | Implements the public API on top of the LOVE modules. |
| `src/common/`, `src/modules/` | LOVE's engine code, nearly unmodified. |
| `src/libraries/` | Libraries vendored by LOVE. |
| `cmake/` | Dependencies, packaging, `fervor_add_game` and the web page shell. |
| `examples/` | Small games. They can also be built against an installed package. |
| `testing/` | The test suite, with LOVE's reference images. |

## Public API

- Each LOVE module is a namespace of free functions (`fervor::graphics`).
- Object types are value handles that derive from `fervor::Object`, which holds
  a counted reference to a `love::Object`. Copies refer to the same object.
  Default constructed handles are empty, and using one throws.
- `src/fervor/internal.h` converts between handles and LOVE objects: `adopt`
  takes over a reference, `wrap` adds one, and `get` returns the LOVE object.
- The copies of a handle share an `Object::Reference`, which is defined in
  `core.cpp`. When the engine shuts down it releases the objects of all
  references, so that no object outlives the modules. The remaining handles
  become empty. This makes global handles and `event::restart` safe.
- The order of shutdown is the game, threads, pending events and channels,
  objects, modules. The steps before the modules repeat until nothing is left. Threads that are still running get a `thread::Interrupted`
  exception from functions that wait, and the engine waits for them.
- Every operation of Box2D that can call user code goes through
  `World::perform`. Until the outermost operation is done it delays the
  destruction of objects and user data, and exceptions from contact callbacks.
  Callbacks can therefore destroy or replace anything, including their world.
- Enums have the same numeric values as LOVE's enums, which `enums.cpp` checks
  at compile time. `toString` and `fromString` use LOVE's names.
- Lua tables became settings structs, optional results are `std::optional`, and
  errors are exceptions. `love::Exception` derives from `fervor::Exception`.
- All indices are 0-based. LOVE's C++ code is mostly 0-based already. The
  exceptions (sound channels, mouse buttons and event messages) are converted
  in `src/fervor`.
- Games derive from `Game`, override callbacks, and use `FERVOR_MAIN`. `run.cpp`
  creates the modules and runs the loop.

## Differences from LOVE's API

- `math::Transform` is a plain value rather than a shared object.
- `physics::Shape::getMassData` scales the inertia by the meter, like the other
  physics functions. LOVE returns it unscaled.
- `math::random(min, max)` and similar functions exclude the maximum, while LOVE
  includes it.
- `physics::Body::setEnabled` cannot be used in callbacks of queries and ray
  casts. Objects cannot be created in `endContact` when destroying an object
  causes it.
- Destroying a joint or body also destroys the gear joints that depend on it.
- If Box2D fails during a time step, `World::update` throws and the world is
  destroyed.
- An exception from a contact callback is thrown by the function that caused the
  callback, after it is done. Other callbacks are skipped until then.
- Errors in screenshot callbacks are thrown by `graphics::present`.
- These functions have no equivalent: `love.data.pack` and `unpack`,
  `love.event.setModalDrawCallback`, `World:getCallbacks`,
  `World:getContactFilter`, functions that LOVE marks as deprecated, and
  Lua-specific filesystem functions.
- `love.window.updateMode` is `getMode` followed by `setMode`, and
  `love.event.wait` is `event::pump` with a negative timeout.
- `event::restart` does not pass a value to the next run. The renderers to
  exclude cannot be configured, only the ones to use.
- Textures with several layers or faces cannot be created with separate images
  for their mipmaps.
- `fervor::network` takes the place of enet and LuaSocket. See `networking.md`.
  https is vendored in `src/libraries`, but not built.
- `fervor::physics3d` and `fervor::audio3d` have no equivalent. See `3d.md`.
- Text input is off until `keyboard::setTextInput(true)`, as in LOVE 12.

## Names

LOVE's code keeps the `love` namespace and its names, so that it stays close to
upstream. Code that is written for Fervor uses `fervor`. Text that developers or
players can see says Fervor. Shaders keep LOVE's names, such as
`love_PixelColor`, so that shaders written for LOVE work.

## Updating LOVE

The code comes from commit `ffdd3f4816c99d2da6279851f38c69a0a20e3c4c` of
https://github.com/love2d/love. To update, diff that commit against the new one
for `src/common`, `src/modules` and `src/libraries`, apply the result, and
change the commit above. Files that only bind Lua (`wrap_*`, `runtime`,
`Reference`, `LuaThread`, `modules/love`) are deleted here, so skip their
changes, but port changes in behavior to `src/fervor`.

The engine code is modified in these places:

- `common/config.h` and `common/Exception.h`
- `modules/physics/box2d`, whose Lua methods are typed C++ methods
- `libraries/box2d`, where contact listeners have a `ContactDestroyed` function
  and contacts without points are not solved, like gears that depend on a
  disabled body
- `modules/thread`, which cannot create Lua threads
- `modules/audio`, `modules/video`: `update` does the work of the threads on
  platforms without them
- `modules/graphics/opengl`: WebGL paths, and storage buffers on OpenGL ES
- Error messages, environment variables and the name that is reported to Vulkan,
  which use the name Fervor and 0-based indices
- `modules/graphics/Mesh.cpp`, whose destructor uses `delete[]`
- Code within `LOVE_EMSCRIPTEN`, and the case of some Windows headers

Dependencies are built from a pinned commit of love2d/megasource, which
`cmake/Dependencies.cmake` downloads, together with Jolt Physics. Set
`FERVOR_MEGASOURCE_DIR` and `FERVOR_JOLT_DIR` to use local copies.
