# Tutorial: building a checkweigher module

**English** | [Русский](checkweigher_example_ru.md)

This tutorial is for readers who can follow basic C code but are new to
MetaCore. We will assemble a module in small steps and explain the purpose of
each part.

By the end, the module will:

- store the permitted range and a measured weight;
- accept a discrete start signal;
- make a reject decision on the signal's rising edge;
- publish fields to an optional metadata registry;
- expose a typed interface to other modules;
- be discovered and bound automatically by the MetaCore manager.

The checkweigher source code is not shipped in the repository. File names in
this tutorial refer to files that you create in your own learning application.

## 1. Define the module boundary

The checkweigher should only own the decision algorithm. ADC input, conveyor
control, and the physical reject mechanism belong in other modules.

Algorithm inputs:

- `minimum_weight` and `maximum_weight` define the accepted range;
- `measured_weight` contains the latest measurement;
- `start_input` asks the module to process that measurement.

The `reject_output` is `true` when the product must be rejected. A decision is
made only when `start_input` changes from `false` to `true`. This transition is
called a rising edge. Without a new edge, the previous output is preserved.

This makes the algorithm independent of how often the application runs the
`RUN` phase.

## 2. Create the public contract

Create a `checkweigher.h` header. It describes only what consumers are allowed
to know; private state does not belong in this header.

```c
#ifndef CHECKWEIGHER_MODULE_H
#define CHECKWEIGHER_MODULE_H

#include "metacore/module_manager.h"

#include <stdbool.h>
#include <stddef.h>

#define CHECKWEIGHER_INTERFACE_ID "device.checkweigher"
#define CHECKWEIGHER_API_MAJOR 1u
#define CHECKWEIGHER_API_MINOR 0u
```

`CHECKWEIGHER_INTERFACE_ID` is a string contract name, not a C function name.
MetaCore uses it to match providers and consumers at startup. Change `MAJOR`
for an incompatible contract change and increase `MINOR` for a compatible
extension.

Define the operation table:

```c
struct checkweigher_api_v1 {
    size_t struct_size;
    void (*set_start)(void *context, bool value);
    void (*set_weight)(void *context, double value);
    bool (*must_reject)(const void *context);
};
```

This is a normal C structure containing function pointers. The `context`
argument lets the same operations work with different state instances.
`struct_size` lets the binding function validate the table and supports future
compatible extensions.

A consumer stores a typed reference:

```c
struct checkweigher_ref {
    const struct checkweigher_api_v1 *api;
    void *context;
};

int checkweigher_ref_bind(void *destination,
                          const struct pm_service_view *service);
```

The reference is empty before `bind all`. During binding, MetaCore passes the
selected service to `checkweigher_ref_bind()`. That function validates the
contract and fills the typed reference.

## 3. Describe imports and exports

The following macros convert the typed contract into MetaCore descriptors:

```c
#define CHECKWEIGHER_REF(pointer)                                      \
    _Generic((pointer), struct checkweigher_ref *: (pointer))

#define CHECKWEIGHER_IMPORT(pointer, instance, dependency_flags)       \
    {                                                                  \
        .interface_id = CHECKWEIGHER_INTERFACE_ID,                     \
        .required_major = CHECKWEIGHER_API_MAJOR,                      \
        .minimum_minor = CHECKWEIGHER_API_MINOR,                       \
        .provider_instance = (instance),                               \
        .flags = (dependency_flags),                                   \
        .destination = CHECKWEIGHER_REF(pointer),                      \
        .bind = checkweigher_ref_bind                                  \
    }

#define CHECKWEIGHER_EXPORT(api_pointer, context_pointer, instance)    \
    {                                                                  \
        .interface_id = CHECKWEIGHER_INTERFACE_ID,                     \
        .major = CHECKWEIGHER_API_MAJOR,                               \
        .minor = CHECKWEIGHER_API_MINOR,                               \
        .instance_name = (instance),                                   \
        .api = _Generic((api_pointer),                                 \
            const struct checkweigher_api_v1 *: (api_pointer)),        \
        .context = (context_pointer)                                   \
    }

#define CHECKWEIGHER_IMPORT_MAIN(pointer, dependency_flags)            \
    CHECKWEIGHER_IMPORT((pointer), PM_DEFAULT_INSTANCE_NAME,           \
                        (dependency_flags))

#define CHECKWEIGHER_EXPORT_MAIN(api_pointer, context_pointer)         \
    CHECKWEIGHER_EXPORT((api_pointer), (context_pointer),              \
                        PM_DEFAULT_INSTANCE_NAME)
```

An import tells the manager which contract and instance are needed, whether the
dependency is required, where the result should be stored, and how to validate
it. An export identifies the provided contract version, operation table, and
state context.

`_Generic` checks the pointer type at compile time. The standard `main` instance
name avoids repeating the same string throughout the project.

Add convenient wrappers:

```c
/* Reports whether the interface was bound successfully. */
static inline bool checkweigher_is_bound(const struct checkweigher_ref *ref)
{
    return ref != NULL && ref->api != NULL;
}



/* Passes the start-input state to the bound instance. */
static inline void checkweigher_set_start(
    const struct checkweigher_ref *ref, bool value)
{
    ref->api->set_start(ref->context, value);
}



/* Passes a measured weight to the bound instance. */
static inline void checkweigher_set_weight(
    const struct checkweigher_ref *ref, double value)
{
    ref->api->set_weight(ref->context, value);
}



/* Returns the most recent reject decision. */
static inline bool checkweigher_must_reject(
    const struct checkweigher_ref *ref)
{
    return ref->api->must_reject(ref->context);
}

#endif
```

The wrappers hide manual `context` forwarding. Call them only after a
successful `bind all` stage.

## 4. Create the private state

In `checkweigher.c`, include the module's own contract and the metadata registry
contract:

```c
#include "modules/checkweigher/checkweigher.h"
#include "modules/metadata_core/metadata_core.h"

#include <string.h>

struct checkweigher_state {
    struct metadata_registry_ref metadata;
    double minimum_weight;
    double maximum_weight;
    double measured_weight;
    bool start_input;
    bool previous_start_input;
    bool reject_output;
};

static struct checkweigher_state checkweigher = {
    .minimum_weight = 90.0,
    .maximum_weight = 110.0,
    .measured_weight = 100.0
};
```

Consumers cannot see this state, so its representation can change without
changing the public contract. `previous_start_input` is used for edge
detection. The manager fills `metadata` if it finds a registry. Static lifetime
is important because the registry stores pointers to the published fields.

## 5. Implement the API operations

```c
/* Stores a new start-input state. */
static void api_set_start(void *context, bool value)
{
    ((struct checkweigher_state *)context)->start_input = value;
}



/* Stores a new weight measurement. */
static void api_set_weight(void *context, double value)
{
    ((struct checkweigher_state *)context)->measured_weight = value;
}



/* Returns the most recent decision. */
static bool api_must_reject(const void *context)
{
    return ((const struct checkweigher_state *)context)->reject_output;
}

static const struct checkweigher_api_v1 checkweigher_api = {
    .struct_size = sizeof(checkweigher_api),
    .set_start = api_set_start,
    .set_weight = api_set_weight,
    .must_reject = api_must_reject
};
```

`checkweigher_api` contains operations, not state. The export supplies the
specific state separately through its `context` field.

## 6. Validate the service during binding

```c
/* Validates a generic service and fills a typed reference. */
int checkweigher_ref_bind(void *destination,
                          const struct pm_service_view *service)
{
    struct checkweigher_ref *ref = destination;
    const struct checkweigher_api_v1 *api;

    if (ref == NULL || service == NULL || service->api == NULL ||
        strcmp(service->interface_id, CHECKWEIGHER_INTERFACE_ID) != 0 ||
        service->major != CHECKWEIGHER_API_MAJOR)
        return -1;

    api = service->api;
    if (api->struct_size < sizeof(*api))
        return -1;

    ref->api = api;
    ref->context = service->context;
    return 0;
}
```

Validation at the typed API boundary protects the application from an invalid
descriptor. A nonzero result stops `bind all`, so work does not start with an
incompatible interface.

## 7. Publish optional metadata

The algorithm should work without an HMI or console, so make the metadata
registry optional:

```c
/* Publishes checkweigher fields to the bound registry. */
static int publish_metadata(struct checkweigher_state *self)
{
    struct metadata_object *object;

    object = self->metadata.api->add_object(
        self->metadata.context, "Devices", "Checkweigher",
        "device.checkweigher");
    if (object == NULL)
        return -1;

    if (self->metadata.api->add_f64(
            self->metadata.context, object, "minimum_weight",
            &self->minimum_weight, NULL, 0.0, 100000.0,
            METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_f64(
            self->metadata.context, object, "maximum_weight",
            &self->maximum_weight, NULL, 0.0, 100000.0,
            METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_f64(
            self->metadata.context, object, "measured_weight",
            &self->measured_weight, NULL, 0.0, 100000.0,
            METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    if (self->metadata.api->add_bool(
            self->metadata.context, object, "start_input",
            &self->start_input, NULL, METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    return self->metadata.api->add_bool(
        self->metadata.context, object, "reject_output",
        &self->reject_output, NULL, METADATA_FLAG_READ_ONLY);
}



/* Publishes metadata only when the optional registry is available. */
static int checkweigher_init(void *instance)
{
    struct checkweigher_state *self = instance;

    if (!metadata_registry_ref_is_bound(&self->metadata))
        return 0;
    return publish_metadata(self);
}
```

`METADATA_FLAG_RECIPE` marks configurable limits. Measurement, input, and
output use `METADATA_FLAG_READ_ONLY`: a presentation layer may display them but
must not modify them.

## 8. Implement the RUN phase

```c
/* Makes a decision on a rising edge during the RUN phase. */
static int checkweigher_step(void *instance, enum pm_phase phase)
{
    struct checkweigher_state *self = instance;
    bool rising_edge;

    if (phase != PM_PHASE_RUN)
        return 0;

    rising_edge = self->start_input && !self->previous_start_input;
    self->previous_start_input = self->start_input;
    if (!rising_edge)
        return 0;

    self->reject_output =
        self->minimum_weight > self->maximum_weight ||
        self->measured_weight < self->minimum_weight ||
        self->measured_weight > self->maximum_weight;
    return 0;
}
```

The current input is saved on every `RUN`, even when no edge is present. An
invalid `minimum > maximum` configuration produces the safe reject decision.
A nonzero function result would report a lifecycle failure.

## 9. Declare the export, import, and lifecycle

```c
static const struct pm_export_desc checkweigher_exports[] = {
    CHECKWEIGHER_EXPORT_MAIN(&checkweigher_api, &checkweigher)
};

static const struct pm_import_desc checkweigher_imports[] = {
    METADATA_REGISTRY_IMPORT_MAIN(
        &checkweigher.metadata,
        PM_DEP_OPTIONAL | PM_DEP_INIT_BEFORE)
};

static const struct pm_lifecycle checkweigher_lifecycle = {
    .init = checkweigher_init,
    .step = checkweigher_step
};
```

The export connects the contract, operations, and state. `PM_DEP_OPTIONAL`
allows operation without the registry. `PM_DEP_INIT_BEFORE` requires an
available registry to initialize before the checkweigher. This simple algorithm
does not need `start`, `stop`, or `deinit` callbacks.

## 10. Register the module

```c
static const struct pm_module_desc checkweigher_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "device.checkweigher",
    .module_name = "Checkweigher",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_RUN),
    .exports = checkweigher_exports,
    .export_count = PM_ARRAY_COUNT(checkweigher_exports),
    .imports = checkweigher_imports,
    .import_count = PM_ARRAY_COUNT(checkweigher_imports),
    .lifecycle = &checkweigher_lifecycle,
    .instance = &checkweigher
};

PM_REGISTER_MODULE(checkweigher_module);
```

`module_id` is the unique technical name, `module_name` is for people,
`phase_mask` adds the module to the `RUN` plan, and `instance` is passed to
lifecycle functions. `magic` and `descriptor_abi` reject incompatible
descriptors.

`PM_REGISTER_MODULE` places a descriptor pointer in the `pm_modules` linker
section. This is why `main()` needs no manual module list. The implementation
file must still be linked into the application.

## 11. Use the API from another module

A consumer stores a typed reference and declares a required import:

```c
#include "checkweigher.h"

struct transport_state {
    struct checkweigher_ref checkweigher;
};

static struct transport_state transport;

static const struct pm_import_desc transport_imports[] = {
    CHECKWEIGHER_IMPORT_MAIN(
        &transport.checkweigher,
        PM_DEP_REQUIRED | PM_DEP_START_BEFORE)
};
```

If no provider exists, `resolve` fails before `init` or `RUN`.
`PM_DEP_START_BEFORE` requires the provider to start before the consumer.

Send a measurement as follows:

```c
checkweigher_set_start(&transport.checkweigher, false);
/* At least one RUN must occur before the input is raised again. */
checkweigher_set_weight(&transport.checkweigher, 125.0);
checkweigher_set_start(&transport.checkweigher, true);
```

After the checkweigher's next execution, read the result with:

```c
bool reject = checkweigher_must_reject(&transport.checkweigher);
```

If the consumer also runs in `RUN`, declare phase ordering explicitly:

```c
static const struct pm_order_desc transport_order[] = {
    { .phase = PM_PHASE_RUN, .after_module_id = "device.checkweigher" }
};
```

The checkweigher now calculates first; transport then reads the decision and
prepares inputs for the next cycle.

Declaring the arrays is not enough. Reference them from the transport module
descriptor:

```c
static const struct pm_module_desc transport_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "device.transport",
    .module_name = "Transport",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_RUN),
    .imports = transport_imports,
    .import_count = PM_ARRAY_COUNT(transport_imports),
    .ordering = transport_order,
    .ordering_count = PM_ARRAY_COUNT(transport_order),
    .lifecycle = &transport_lifecycle,
    .instance = &transport
};

PM_REGISTER_MODULE(transport_module);
```

Here, `transport_lifecycle` stands for the consumer's own callback table. The
important fields are `imports` and `ordering`: without them, the manager cannot
see the arrays that were declared above.

## 12. Include the learning module in an application

MetaCore binds interfaces at startup, but it does not compile source files.
After creating the files, add them to your own target:

```cmake
add_executable(checkweigher_tutorial
    source/tutorial_main.c
    source/metacore/metadata.c
    source/metacore/interfaces.c
    source/metacore/module_manager.c
    source/modules/metadata_core/metadata_core.c
    source/modules/checkweigher/checkweigher.c
    source/modules/transport/transport.c)

target_include_directories(checkweigher_tutorial PRIVATE source)
```

This learning target is not part of the standard MetaCore build. It works after
you create the listed tutorial files. If a module object file is not linked,
its registration entry cannot appear in the executable.

The entry point runs the common lifecycle:

```text
discover -> resolve -> build plans -> bind all
         -> init all -> start all -> RUN
         -> destroy
```

Call `RUN` repeatedly to process multiple products. `pm_manager_destroy()`
stops and deinitializes started modules in reverse order.

## 13. Verify the result

Check these three sequences:

1. Weight `100.0` with a new edge produces `reject_output == false`.
2. Lower the input, run one `RUN`, then send `125.0` with a new edge; the result
   becomes `true`.
3. With `minimum_weight > maximum_weight`, the next product is rejected.

Enable detailed logging while learning:

```c
pm_manager_set_log(manager, stderr, PM_LOG_DEBUG);
```

The log should show module `device.checkweigher`, its version `1.0` export, the
bound consumer import, and calculated `RUN` ordering.

## Common mistakes

### The module is not discovered

Make sure its implementation participates in the target and contains
`PM_REGISTER_MODULE`. A module inside a static library may require
`--whole-archive`.

### `resolve` cannot find the interface

Compare the `interface_id`, `MAJOR` version, and instance name in the import and
export. String values must match exactly.

### `bind all` fails

Check `struct_size`, the API table type, and the binding function.

### The decision does not change

Changing the weight alone is not a processing command. Lower the input, execute
`RUN`, and then raise it again.

### Calling the API crashes

Do not call wrappers before a successful `bind all`. Check
`checkweigher_is_bound()` before using an optional import.

## What you should understand

A normal `#include` only made declarations visible to the compiler. It did not
select a provider or fill `struct checkweigher_ref`.

At startup MetaCore:

1. discovers registered descriptors;
2. matches imports and exports by contract, version, and instance;
3. calculates safe lifecycle and phase ordering;
4. gives the consumer the provider's operation table and context.

This is startup-time dependency resolution and interface binding for statically
linked C modules.
