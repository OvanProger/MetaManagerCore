# Example 1: automatic module lifecycle

**English** | [Русский](example_1_ru.md)

The first example demonstrates MetaCore’s main operating model: an application
contains several independent modules, and the manager discovers them, binds
their dependencies, and calls them in the correct order.

If you are new to the framework, start with this example.

## What happens in the program

The application contains four enabled modules:

```text
metadata_core
     ├──────────────→ counter
     ├──────────────→ monitor
     └──────────────→ console

counter ────────────→ monitor
```

- `metadata_core` stores descriptions of objects and their fields;
- `counter` increments a value during the `RUN` phase;
- `monitor` reads the counter and calculates a scaled value;
- `console` prints the collected metadata during the `REPORT` phase.

An arrow means that the module on the right needs an interface from the module
on the left. These connections are not hard-coded in `main()`: each consumer
declares them in its `pm_import_desc` array.

## Where the code lives

Entry point:

```text
source/example_1_main.c
```

Modules used by the example:

```text
source/modules/metadata_core/
source/modules/counter/
source/modules/monitor/
source/modules/console/
source/modules/cycle/
```

`example_1_main.c` knows nothing about the modules’ private structures. It only
uses the MetaCore manager and runs the common application lifecycle.

## Execution order

After discovery, the manager can see all imports and exports. It then builds
plans similar to:

```text
INIT:   metadata_core -> counter -> monitor
RUN:    counter -> monitor
REPORT: console
```

The exact position of an independent module is not part of the contract. What
matters is that declared constraints are respected. For example, `monitor`
explicitly requires `counter` to run before it during `RUN`.

The program performs five work cycles:

```c
for (cycle = 0u; cycle < 5u; ++cycle)
    pm_manager_execute_phase(manager, PM_PHASE_RUN);
```

The `REPORT` phase then asks `console` to print the values. The final counter
value is therefore five, and the monitor sees the same value.

## Build and run

The most direct script is:

```bat
build\build_manual.cmd
bin\example_1.exe
```

Or build both examples with:

```bat
build\build_make.cmd
```

The output first lists discovered modules, resolved connections, and execution
plans. It then prints the metadata registry containing the counter and monitor.

## Additional modes

### Without the console view

```bat
bin\example_1.exe --headless
```

The `console` module is disabled before dependencies are resolved. The counter
and monitor algorithms continue to run, but final metadata is not printed.

### Dependency-cycle diagnostics

```bat
bin\example_1.exe --cycle
```

The program enables two test modules that require each other. The manager does
not guess an order; it reports the connections that form the cycle. Detecting
this expected error counts as success for the diagnostic mode.

### Missing-instance diagnostics

```bat
bin\example_1.exe --missing-instance
```

A test module requests a counter instance named `missing`, which does not exist.
The error lists the required interface and available candidates. This shows why
declared dependencies are easier to diagnose than hidden global pointers: an
invalid configuration is found before application logic starts.

## Experiments to try

1. Change the cycle count from five to ten and inspect the final counter value.
2. Disable `demo.monitor` with `pm_manager_enable()` before `resolve`.
3. Make the counter’s metadata import required and remove `metadata_core` from
   the build; the manager will explain which service is missing.
4. Add another metadata field to the monitor.

These experiments make the separation of responsibilities clear: `main()`
controls the application, the manager controls connections and ordering, and
each module owns only its own logic.
