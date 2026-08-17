#include "metadata_core.h"

#include <stdlib.h>

struct metadata_core_state {
    struct metadata_registry *registry;
};

static struct metadata_core_state metadata_core;



// Добавляет новый объект в реестр метаданных из внешнего API-слоя.
static struct metadata_object *api_add_object(void *context, const char *category,
                                             const char *name, const char *owner)
{
    struct metadata_core_state *self = context;
    return metadata_add_object(self->registry, category, name, owner);
}



// Добавляет булево поле в текущий объект метаданных через общий API.
static int api_add_bool(void *context, struct metadata_object *object, const char *name,
                        bool *value, const bool *active, unsigned flags)
{
    (void)context;
    return metadata_add_bool(object, name, value, active, flags);
}



// Добавляет знаковое целое поле со значением и диапазоном в реестр метаданных.
static int api_add_i32(void *context, struct metadata_object *object, const char *name,
                       int32_t *value, const bool *active, int32_t minimum,
                       int32_t maximum, unsigned flags)
{
    (void)context;
    return metadata_add_i32(object, name, value, active, minimum, maximum, flags);
}



// Добавляет беззнаковое целое поле со значением и диапазоном в реестр метаданных.
static int api_add_u32(void *context, struct metadata_object *object, const char *name,
                       uint32_t *value, const bool *active, uint32_t minimum,
                       uint32_t maximum, unsigned flags)
{
    (void)context;
    return metadata_add_u32(object, name, value, active, minimum, maximum, flags);
}



// Добавляет поле с плавающей точкой и диапазоном значений в метаданные объекта.
static int api_add_f64(void *context, struct metadata_object *object, const char *name,
                       double *value, const bool *active, double minimum,
                       double maximum, unsigned flags)
{
    (void)context;
    return metadata_add_f64(object, name, value, active, minimum, maximum, flags);
}



// Добавляет строковое поле в объект и сохраняет длину буфера для сериализации.
static int api_add_string(void *context, struct metadata_object *object, const char *name,
                          char *value, size_t capacity, const bool *active, unsigned flags)
{
    (void)context;
    return metadata_add_string(object, name, value, capacity, active, flags);
}



// Печатает содержимое реестра метаданных для диагностики и отладки рантайма.
static void api_print(void *context, FILE *stream)
{
    struct metadata_core_state *self = context;
    metadata_dump(self->registry, stream);
}



// Экспортирует набор методов API реестра метаданных для остальных модулей.
static const struct metadata_registry_api_v1 metadata_api = {
    .struct_size = sizeof(metadata_api),
    .add_object = api_add_object,
    .add_bool = api_add_bool,
    .add_i32 = api_add_i32,
    .add_u32 = api_add_u32,
    .add_f64 = api_add_f64,
    .add_string = api_add_string,
    .print = api_print
};



// Создаёт внутренний реестр метаданных при инициализации модуля.
static int metadata_init(void *instance)
{
    struct metadata_core_state *self = instance;
    self->registry = metadata_registry_create();
    return self->registry == NULL ? -1 : 0;
}



// Освобождает реестр метаданных при завершении работы модуля.
static void metadata_deinit(void *instance)
{
    struct metadata_core_state *self = instance;
    metadata_registry_destroy(self->registry);
    self->registry = NULL;
}



// Экспортирует API реестра метаданных в менеджер модулей.
static const struct pm_export_desc metadata_exports[] = {
    METADATA_REGISTRY_EXPORT_MAIN(&metadata_api, &metadata_core)
};



// Задаёт жизненный цикл модуля реестра метаданных.
static const struct pm_lifecycle metadata_lifecycle = {
    .init = metadata_init,
    .deinit = metadata_deinit
};



// Регистрирует модуль ядра метаданных в системе модулей.
static const struct pm_module_desc metadata_core_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "core.metadata",
    .module_name = "Динамический реестр метаданных",
    .default_enabled = true,
    .exports = metadata_exports,
    .export_count = PM_ARRAY_COUNT(metadata_exports),
    .lifecycle = &metadata_lifecycle,
    .instance = &metadata_core
};

PM_REGISTER_MODULE(metadata_core_module);
