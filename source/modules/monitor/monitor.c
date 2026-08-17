#include "monitor.h"
#include "modules/counter/counter.h"
#include "modules/metadata_core/metadata_core.h"

#include <stdint.h>

struct monitor_state {
    struct metadata_registry_ref metadata;
    struct counter_ref counter;
    uint32_t observed_value;
    double scaled_value;
    bool source_active;
};

static struct monitor_state monitor;



// Публикует состояние монитора в реестр метаданных так, чтобы его можно было наблюдать в рантайме.
static int monitor_publish_metadata(struct monitor_state *self)
{
    struct metadata_object *object;

    object = self->metadata.api->add_object(self->metadata.context, "Управление", "Монитор счётчика",
                                            "demo.monitor");
    if (object == NULL)
        return -1;
    if (self->metadata.api->add_u32(self->metadata.context, object, "Полученное значение",
                                    &self->observed_value, &self->source_active,
                                    0u, UINT32_MAX, METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    if (self->metadata.api->add_f64(self->metadata.context, object, "Масштабированное значение",
                                    &self->scaled_value, NULL, 0.0, 1000000.0,
                                    METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    return self->metadata.api->add_bool(self->metadata.context, object, "Источник активен",
                                        &self->source_active, NULL, METADATA_FLAG_READ_ONLY);
}



// Подготавливает состояние монитора и публикует его метаданные, если реестр доступен.
static int monitor_init(void *instance)
{
    struct monitor_state *self = instance;

    self->source_active = true;
    /* Связь с Counter API обязательна, а отображение метаданных — нет. */
    if (!metadata_registry_ref_is_bound(&self->metadata))
        return 0;
    return monitor_publish_metadata(self);
}



// Считывает текущее значение counter и пересчитывает масштабированную величину в фазе RUN.
static int monitor_step(void *instance, enum pm_phase phase)
{
    struct monitor_state *self = instance;
    if (phase == PM_PHASE_RUN) {
        self->observed_value = counter_get_value(&self->counter);
        self->scaled_value = (double)self->observed_value * 0.1;
    }
    return 0;
}



// Подключает монитора к реестру метаданных и обязательному API счётчика.
static const struct pm_import_desc monitor_imports[] = {
    METADATA_REGISTRY_IMPORT_MAIN(&monitor.metadata, PM_DEP_OPTIONAL | PM_DEP_INIT_BEFORE),
    COUNTER_IMPORT_MAIN(&monitor.counter, PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE)
};



// Задаёт порядок выполнения монитором после счётчика в фазе RUN.
static const struct pm_order_desc monitor_order[] = {
    { .phase = PM_PHASE_RUN, .after_module_id = "demo.counter" }
};



// Описывает жизненный цикл модуля монитора.
static const struct pm_lifecycle monitor_lifecycle = {
    .init = monitor_init,
    .step = monitor_step
};



// Регистратор модуля монитора с зависимостями и фазами выполнения.
static const struct pm_module_desc monitor_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "demo.monitor",
    .module_name = "Потребитель типизированного Counter API",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_RUN),
    .imports = monitor_imports,
    .import_count = PM_ARRAY_COUNT(monitor_imports),
    .ordering = monitor_order,
    .ordering_count = PM_ARRAY_COUNT(monitor_order),
    .lifecycle = &monitor_lifecycle,
    .instance = &monitor
};

PM_REGISTER_MODULE(monitor_module);
