#include "console.h"
#include "modules/metadata_core/metadata_core.h"

struct console_state {
    struct metadata_registry_ref metadata;
};

static struct console_state console_reporter;

/* Печатает реестр метаданных при выполнении фазы REPORT. */
static int console_step(void *instance, enum pm_phase phase)
{
    struct console_state *self = instance;
    if (phase == PM_PHASE_REPORT)
        self->metadata.api->print(self->metadata.context, stdout);
    return 0;
}

static const struct pm_import_desc console_imports[] = {
    METADATA_REGISTRY_IMPORT_MAIN(&console_reporter.metadata,
                                 PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE)
};

static const struct pm_lifecycle console_lifecycle = {
    .step = console_step
};

static const struct pm_module_desc console_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "demo.console",
    .module_name = "Консольное представление метаданных",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_REPORT),
    .imports = console_imports,
    .import_count = PM_ARRAY_COUNT(console_imports),
    .lifecycle = &console_lifecycle,
    .instance = &console_reporter
};

PM_REGISTER_MODULE(console_module);
