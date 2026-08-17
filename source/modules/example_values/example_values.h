#ifndef EXAMPLE_VALUES_API_H
#define EXAMPLE_VALUES_API_H

#include "metacore/module_manager.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Контракт первого демонстрационного модуля.
 * Потребитель видит только функции API, а сами переменные остаются во владении
 * модуля example.values.
 */
#define EXAMPLE_VALUES_INTERFACE_ID "example.values"
#define EXAMPLE_VALUES_API_MAJOR 1u
#define EXAMPLE_VALUES_API_MINOR 0u

struct example_values_api_v1 {
    size_t struct_size;

    int (*set_bool)(void *context, bool value);
    int (*set_i32)(void *context, int32_t value);
    int (*set_u32)(void *context, uint32_t value);
    int (*set_f64)(void *context, double value);
    int (*set_string)(void *context, const char *value);

    bool (*get_bool)(const void *context);
    int32_t (*get_i32)(const void *context);
    uint32_t (*get_u32)(const void *context);
    double (*get_f64)(const void *context);
    const char *(*get_string)(const void *context);
};

struct example_values_ref {
    const struct example_values_api_v1 *api;
    void *context;
};

/* Проверяет сервис значений и заполняет типизированную ссылку. */
int example_values_ref_bind(void *destination, const struct pm_service_view *service);

#define EXAMPLE_VALUES_IMPORT(pointer, dependency_flags)                    \
    {                                                                        \
        .interface_id = EXAMPLE_VALUES_INTERFACE_ID,                         \
        .required_major = EXAMPLE_VALUES_API_MAJOR,                          \
        .minimum_minor = EXAMPLE_VALUES_API_MINOR,                           \
        .provider_instance = PM_DEFAULT_INSTANCE_NAME,                       \
        .flags = (dependency_flags),                                         \
        .destination = (pointer),                                            \
        .bind = example_values_ref_bind                                      \
    }

#define EXAMPLE_VALUES_EXPORT(api_pointer, context_pointer)                 \
    {                                                                        \
        .interface_id = EXAMPLE_VALUES_INTERFACE_ID,                         \
        .major = EXAMPLE_VALUES_API_MAJOR,                                   \
        .minor = EXAMPLE_VALUES_API_MINOR,                                   \
        .instance_name = PM_DEFAULT_INSTANCE_NAME,                           \
        .api = (api_pointer),                                                \
        .context = (context_pointer)                                         \
    }

#endif
