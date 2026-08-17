#include "counter.h"
#include "modules/metadata_core/metadata_core.h"

#include <limits.h>

struct counter_state {
    struct metadata_registry_ref metadata;
    uint32_t value;
    bool enabled;
    /* Размер задан в байтах; UTF-8 русский текст занимает больше одного байта на символ. */
    char description[128];
};

static struct counter_state counter = {
    .enabled = true,
    .description = "Счётчик, обнаруженный через linker section"
};



// Возвращает текущее числовое значение счётчика для внешнего API.
static uint32_t counter_api_get(void *context)
{
    const struct counter_state *self = context;
    return self->value;
}



// Сбрасывает счётчик в исходное нулевое состояние.
static void counter_api_reset(void *context)
{
    struct counter_state *self = context;
    self->value = 0u;
}



// Создаёт публичный набор функций API счётчика для других модулей.
static const struct counter_api_v1 counter_api = {
    .struct_size = sizeof(counter_api),
    .get_value = counter_api_get,
    .reset = counter_api_reset
};



// Публикует параметры счётчика в реестр метаданных, чтобы их можно было отобразить или сериализовать.
static int counter_publish_metadata(struct counter_state *self)
{
    struct metadata_object *object;

    object = self->metadata.api->add_object(self->metadata.context, "Устройства", "Демо-счётчик",
                                            "demo.counter");
    if (object == NULL)
        return -1;
    if (self->metadata.api->add_u32(self->metadata.context, object, "Значение", &self->value,
                                    &self->enabled, 0u, UINT32_MAX,
                                    METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    if (self->metadata.api->add_bool(self->metadata.context, object, "Разрешён", &self->enabled,
                                    NULL, METADATA_FLAG_RECIPE) != 0)
        return -1;
    return self->metadata.api->add_string(self->metadata.context, object, "Описание",
                                         self->description, sizeof(self->description),
                                         NULL, METADATA_FLAG_READ_ONLY);
}



// Инициализирует счётчик и публикует метаданные только при наличии связанного реестра.
static int counter_init(void *instance)
{
    struct counter_state *self = instance;

    /* Алгоритм счётчика работает и без метаданных; пропускается только публикация. */
    if (!metadata_registry_ref_is_bound(&self->metadata))
        return 0;
    return counter_publish_metadata(self);
}



// Выполняет шаг счётчика в фазе RUN и увеличивает значение при активном состоянии.
static int counter_step(void *instance, enum pm_phase phase)
{
    struct counter_state *self = instance;
    if (phase == PM_PHASE_RUN && self->enabled)
        ++self->value;
    return 0;
}



// Описывает экспортируемый API счётчика для менеджера модулей.
static const struct pm_export_desc counter_exports[] = {
    COUNTER_EXPORT_MAIN(&counter_api, &counter)
};



// Подключает реестр метаданных к счётчику на этапе инициализации.
static const struct pm_import_desc counter_imports[] = {
    METADATA_REGISTRY_IMPORT_MAIN(&counter.metadata, PM_DEP_OPTIONAL | PM_DEP_INIT_BEFORE)
};



// Задаёт жизненный цикл компонента счётчика: инициализация и запуск.
static const struct pm_lifecycle counter_lifecycle = {
    .init = counter_init,
    .step = counter_step
};



// Регистратор модуля счётчика с его экспортами и зависимостями.
static const struct pm_module_desc counter_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "demo.counter",
    .module_name = "Демонстрационный счётчик",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_RUN),
    .exports = counter_exports,
    .export_count = PM_ARRAY_COUNT(counter_exports),
    .imports = counter_imports,
    .import_count = PM_ARRAY_COUNT(counter_imports),
    .lifecycle = &counter_lifecycle,
    .instance = &counter
};

PM_REGISTER_MODULE(counter_module);
