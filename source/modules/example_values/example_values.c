#include "example_values.h"
#include "modules/metadata_core/metadata_core.h"

#include <stdio.h>
#include <string.h>

/*
 * Первый модуль хранит по одному значению каждого типа, который сейчас
 * поддерживает реестр метаданных MetaCore.
 */
struct example_values_state {
    struct metadata_registry_ref metadata;
    bool somebool;
    int32_t someint;
    uint32_t someuint;
    double somefloat;
    char somestring[64];
};

static struct example_values_state values = {
    .somestring = "начальное значение"
};

/* Изменяет логическое демонстрационное значение. */
static int set_bool(void *context, bool value)
{
    ((struct example_values_state *)context)->somebool = value;
    return 0;
}



/* Изменяет знаковое значение после проверки допустимого диапазона. */
static int set_i32(void *context, int32_t value)
{
    if (value < -1000 || value > 1000)
        return -1;
    ((struct example_values_state *)context)->someint = value;
    return 0;
}



/* Изменяет беззнаковое значение после проверки верхней границы. */
static int set_u32(void *context, uint32_t value)
{
    if (value > 2000u)
        return -1;
    ((struct example_values_state *)context)->someuint = value;
    return 0;
}



/* Изменяет вещественное значение после проверки допустимого диапазона. */
static int set_f64(void *context, double value)
{
    if (value < -100.0 || value > 100.0)
        return -1;
    ((struct example_values_state *)context)->somefloat = value;
    return 0;
}



/* Безопасно копирует новую строку во внутренний буфер модуля. */
static int set_string(void *context, const char *value)
{
    struct example_values_state *self = context;
    int written;

    if (value == NULL)
        return -1;
    written = snprintf(self->somestring, sizeof(self->somestring), "%s", value);
    return written < 0 || (size_t)written >= sizeof(self->somestring) ? -1 : 0;
}



/* Возвращает текущее логическое значение. */
static bool get_bool(const void *context)
{
    return ((const struct example_values_state *)context)->somebool;
}



/* Возвращает текущее знаковое значение. */
static int32_t get_i32(const void *context)
{
    return ((const struct example_values_state *)context)->someint;
}



/* Возвращает текущее беззнаковое значение. */
static uint32_t get_u32(const void *context)
{
    return ((const struct example_values_state *)context)->someuint;
}



/* Возвращает текущее вещественное значение. */
static double get_f64(const void *context)
{
    return ((const struct example_values_state *)context)->somefloat;
}



/* Возвращает адрес текущей строки, принадлежащей модулю. */
static const char *get_string(const void *context)
{
    return ((const struct example_values_state *)context)->somestring;
}



/* Таблица функций — версионируемый интерфейс между двумя модулями. */
static const struct example_values_api_v1 values_api = {
    .struct_size = sizeof(values_api),
    .set_bool = set_bool,
    .set_i32 = set_i32,
    .set_u32 = set_u32,
    .set_f64 = set_f64,
    .set_string = set_string,
    .get_bool = get_bool,
    .get_i32 = get_i32,
    .get_u32 = get_u32,
    .get_f64 = get_f64,
    .get_string = get_string
};

/* При инициализации значения публикуются в общем реестре метаданных. */
static int values_init(void *instance)
{
    struct example_values_state *self = instance;
    struct metadata_object *object;

    object = self->metadata.api->add_object(self->metadata.context,
                                             "Примеры", "Все типы",
                                             "example.values");
    if (object == NULL)
        return -1;
    if (self->metadata.api->add_bool(self->metadata.context, object,
                                     "somebool", &self->somebool, NULL,
                                     METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_i32(self->metadata.context, object,
                                    "someint", &self->someint, NULL,
                                    -1000, 1000, METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_u32(self->metadata.context, object,
                                    "someuint", &self->someuint, NULL,
                                    0u, 2000u, METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_f64(self->metadata.context, object,
                                    "somefloat", &self->somefloat, NULL,
                                    -100.0, 100.0, METADATA_FLAG_RECIPE) != 0)
        return -1;
    return self->metadata.api->add_string(self->metadata.context, object,
                                           "somestring", self->somestring,
                                           sizeof(self->somestring), NULL,
                                           METADATA_FLAG_RECIPE);
}

static const struct pm_export_desc values_exports[] = {
    EXAMPLE_VALUES_EXPORT(&values_api, &values)
};

static const struct pm_import_desc values_imports[] = {
    METADATA_REGISTRY_IMPORT_MAIN(&values.metadata,
                                  PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE)
};

static const struct pm_lifecycle values_lifecycle = {
    .init = values_init
};

static const struct pm_module_desc values_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "example.values",
    .module_name = "Пример полей всех поддерживаемых типов",
    .default_enabled = true,
    .exports = values_exports,
    .export_count = PM_ARRAY_COUNT(values_exports),
    .imports = values_imports,
    .import_count = PM_ARRAY_COUNT(values_imports),
    .lifecycle = &values_lifecycle,
    .instance = &values
};

PM_REGISTER_MODULE(values_module);
