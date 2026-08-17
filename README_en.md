# MetaCore

**English** | [Русский](README_ru.md)

The name “MetaCore” is historical: the project grew out of a framework that
generated HMI metadata for embedded systems.

MetaCore is a small modular framework written in C11. It helps you assemble an
application from independent components, describe the connections between them
explicitly, and start them in the correct order.

MetaCore is not intended to be a prebuilt binary library. It is a foundational
mechanism compiled as part of an application. Its key feature is startup-time
dependency resolution and interface binding between modules that have already
been linked statically into the same executable.

This is late binding relative to compilation: a provider is not selected by a
direct source-level call, but by the manager after MetaCore starts. It is not
dynamic DLL loading or late machine-code linking—the complete code is already
inside the program when `discover` begins. The precise description is
**startup-time dependency resolution and interface binding**.

Imagine a device-control program: one module reads a sensor, another processes
the measurement, and a third displays the result. Without a shared mechanism,
the entry point gradually fills up with manual calls such as `init_sensor()`,
`init_logic()`, and `start_console()`, along with global pointers passed between
components. As the application grows, it becomes harder to see what depends on
what and which component must start first.

In MetaCore, each module declares:

- which interfaces it provides;
- which interfaces it requires;
- what it needs to do during initialization, startup, work cycles, and shutdown;
- whether another module must run before or after it.

The manager discovers registered modules, validates their dependencies, binds
interfaces, and builds execution plans. If a required interface is missing, a
version is incompatible, or dependencies form a cycle, the application reports
a clear startup error instead of failing unpredictably while doing real work.

## How is this different from an ordinary `#include`?

`#include` and MetaCore solve different problems and are used together.

An `#include` directive inserts the contents of a header during compilation. It
lets the compiler know function names and data types, but it does not tell the
program whether an implementation is present at startup, which instance should
be selected, or in what order components should be initialized.

| Ordinary `#include` | MetaCore |
|---|---|
| Makes declarations visible to the compiler | Finds an interface implementation in the application |
| Type-checks an individual call | Checks the interface name and version |
| Does not connect components | Explicitly binds a provider to a consumer |
| Does not manage startup order | Builds `init`, `start`, `RUN`, and `REPORT` plans |
| Does not detect dependency cycles | Detects a cycle before application logic runs |

For example:

```c
#include "modules/counter/counter.h"
```

allows code to use `struct counter_ref`. Only a MetaCore import tells the
manager, “this module needs version 1.x of the counter interface”:

```c
COUNTER_IMPORT_MAIN(
    &consumer.counter,
    PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE)
```

The header therefore describes a contract to the compiler, while MetaCore finds
and connects an implementation of that contract inside the application.

## Module portability

The concise rule is:

> If MetaCore has already been ported to and can be built for a target platform,
> a module’s source code is portable between MetaCore projects as long as the
> module interacts with its environment only through declared interfaces and
> the project provides all required dependencies in compatible versions.

In short, if MetaCore builds for a platform and the required C runtime is
available, a module whose dependencies are expressed through MetaCore can be
built for that platform as well.

This applies to both desktop and embedded systems. A checkweigher algorithm,
for example, can be identical on Windows and on a microcontroller. Only the
low-level modules differ: a desktop build might receive measurements from a
simulator, while an embedded build uses an ADC driver.

```text
checkweigher algorithm
          ↓
 measurement interface
     ↙           ↘
desktop simulator  microcontroller driver
```

A module does not search for dependencies itself. It declares imports, and the
MetaCore manager resolves and binds them. The portable unit is the module’s
source code and public contract—not an object file or executable built for a
different architecture.

Direct calls to WinAPI, POSIX, hardware registers, or application globals reduce
portability. Isolate such details in platform modules and expose them to
algorithms through small interfaces.

## Module layout

Each module has its own directory:

```text
source/modules/<module_name>/
├── <module_name>.c
└── <module_name>.h
```

The header contains the public contract. The `.c` file contains private state,
operation implementations, and a `pm_module_desc`. A module is registered with
one line:

```c
static const struct pm_module_desc module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "example.module",
    .module_name = "Example module",
    .default_enabled = true,
    .lifecycle = &module_lifecycle,
    .instance = &module_state
};

PM_REGISTER_MODULE(module);
```

There is no need to register it manually in `main()`. Its `.c` file must still
participate in linking; otherwise its registration record cannot appear in the
`pm_modules` section.

## Application lifecycle

The entry point explicitly runs the MetaCore stages:

```text
discover -> resolve -> build plans -> bind all
         -> init all -> start all -> execute phases
         -> stop all -> deinit all
```

- `discover` finds module descriptors;
- `resolve` matches imports to exports;
- `build plans` validates the graph and calculates ordering;
- `bind all` gives consumers references to provider interfaces;
- `init` and `start` prepare modules;
- `RUN` and `REPORT` execute application work;
- `stop` and `deinit` release resources in reverse order.

`PM_DEP_INIT_BEFORE` and `PM_DEP_START_BEFORE` order providers and consumers.
Phase ordering is expressed with `pm_order_desc` entries.

## Project layout

```text
MetaCore/
├── source/
│   ├── metacore/                 # framework core
│   ├── modules/                  # application and platform modules
│   ├── example_1_main.c
│   └── example_2_main.c
├── doc/                          # guides
├── build/                        # build scripts and descriptions
├── bin/                          # executables
└── obj/                          # intermediate files
```

## Building and running the examples

The scripts can be launched from any working directory:

```bat
build\build_make.cmd
build\build_ninja.cmd
build\build_manual.cmd
build\build_example_2.cmd
build\build_cmake.cmd
```

Make, Ninja, and CMake build both examples:

```text
bin/example_1.exe
bin/example_2.exe
```

Object and other intermediate files are created under `obj`.

You can also invoke the build tools directly:

```powershell
mingw32-make -f build/Makefile
ninja -f build/build.ninja
cmake -S . -B obj/cmake -G Ninja
cmake --build obj/cmake
```

## Supported toolchains

MetaCore targets GCC-compatible C11 toolchains with a GNU-compatible linker.
The provided scripts use GCC/MinGW; CMake also accepts regular Clang when paired
with a compatible linker. MSVC is not supported because module registration
currently relies on the `pm_modules` section and the `__start_pm_modules` /
`__stop_pm_modules` symbols.

The `.github/workflows/build.yml` workflow repeats the build on GitHub Actions
and runs every existing diagnostic mode and the second example.

## Diagnostics

By default, the manager writes discovered modules, resolved connections, and
execution plans to `stdout`. Enable more detailed output with:

```c
pm_manager_set_log(manager, stderr, PM_LOG_DEBUG);
```

Disable logging completely by passing a null stream:

```c
pm_manager_set_log(manager, NULL, PM_LOG_ERROR);
```

## Current limitations

- Modules are linked into the executable and are not loaded as DLLs.
- The registry and lifecycle manager are designed for single-threaded control.
- Registration through `__start_pm_modules` / `__stop_pm_modules` currently
  requires a GNU-compatible linker.
- Modules placed in a static library may require `--whole-archive` so that the
  linker includes their object files.
- MetaCore assumes a sufficient C runtime implementation; the platform port
  determines which concrete facilities are available.

## License

MetaCore is available under the [MIT License](LICENSE).

Detailed guides:

- [`doc/example_1_en.md`](doc/example_1_en.md) — automatic lifecycle,
  dependencies, and work phases;
- [`doc/example_2_en.md`](doc/example_2_en.md) — public API and a manual one-shot
  call;
- [`doc/checkweigher_example_en.md`](doc/checkweigher_example_en.md) — a
  self-contained guide to creating a checkweigher module.
