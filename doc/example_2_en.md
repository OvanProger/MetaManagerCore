# Example 2: public API and a manual module call

**English** | [Русский](example_2_ru.md)

The second example answers a practical question: how can one module safely
modify another module’s data without accessing its private structure?

It also demonstrates a manual one-shot call. MetaCore creates and binds the
components, while the application decides when to call `manual_process()`.

## Participants

```text
metadata_core
      ↑
example_values ← example_randomizer
                         ↑
                  manual_process()
                         ↑
                 example_2_main.c
```

- `metadata_core` provides the shared metadata registry;
- `example_values` owns values of every supported type;
- `example_randomizer` obtains the values API, writes random data, and prints it;
- `example_2_main.c` starts MetaCore and explicitly calls `manual_process()` once.

## Where the code lives

```text
source/example_2_main.c
source/modules/metadata_core/metadata_core.c
source/modules/example_values/example_values.c
source/modules/example_values/example_values.h
source/modules/example_randomizer/example_randomizer.c
source/modules/example_randomizer/example_randomizer.h
```

## Why the state is private

Five variables live inside `struct example_values_state`:

```text
somebool    bool
someint     int32_t
someuint    uint32_t
somefloat   double
somestring  char[]
```

No other module receives a pointer to this structure or needs to know its
layout. Instead, `example_values.h` publishes an operation table:

```c
struct example_values_api_v1 {
    size_t struct_size;
    int (*set_bool)(void *context, bool value);
    int (*set_i32)(void *context, int32_t value);
    /* Remaining operations omitted for brevity. */
};
```

The data owner remains in control: a setter can validate a range, reject an
oversized string, or change the private representation later. Consumers do not
need to rewrite their logic.

## How the modules find each other

`example_values` exports the `example.values` interface. `example_randomizer`
declares a required import of that same interface:

```c
EXAMPLE_VALUES_IMPORT(
    &randomizer.values,
    PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE)
```

During `resolve`, the manager finds a compatible export. During `bind all`, it
writes the API and context into `randomizer.values`. If the provider is absent
or its version is incompatible, application initialization never starts.

An ordinary `#include "example_values.h"` only tells the compiler about the
types. The MetaCore import finds the concrete implementation in the application.

## Why use a manual call?

Not every operation should run continuously in `RUN`. Randomizing values is a
command that should happen on request, so it is exposed as an ordinary function:

```c
int manual_process(void);
```

Before calling it, `example_2_main.c` starts the complete manager lifecycle.
Consequently, `manual_process()` already has a bound reference to
`example_values`.

In a larger application, such a call might be triggered by a button, a network
command, or a state-machine transition.

## Build and run

Use the dedicated script:

```bat
build\build_example_2.cmd
bin\example_2.exe
```

Example output:

```text
somebool - true
someint - -314
someuint - 1207
somefloat - 42.18
somestring - gamma
```

Numbers and text change between runs. The decimal separator may be a period or
comma depending on the system locale. The real program currently chooses from
Russian UTF-8 sample strings, so its final line may contain Cyrillic text.

## What this example demonstrates

1. One module remains the sole owner of its state.
2. The consumer uses a versioned interface.
3. The manager validates the dependency before the application call.
4. Metadata points to the owner’s real variables and immediately reflects new
   values.
5. MetaCore’s lifecycle does not prohibit ordinary functions; it ensures the
   environment is ready before they are called.

As an experiment, add another range check to `example_values` or call
`manual_process()` several times. There is no need to register or bind the
module again.
