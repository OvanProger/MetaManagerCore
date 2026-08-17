#ifndef COUNTER_API_H
#define COUNTER_API_H

#include "metacore/module_manager.h"

#define COUNTER_INTERFACE_ID "demo.counter"
#define COUNTER_API_MAJOR 1u
#define COUNTER_API_MINOR 0u

struct counter_api_v1 {
    size_t struct_size;
    uint32_t (*get_value)(void *context);
    void (*reset)(void *context);
};

struct counter_ref {
    const struct counter_api_v1 *api;
    void *context;
};

/* Проверяет сервис счётчика и заполняет типизированную ссылку. */
int counter_ref_bind(void *destination, const struct pm_service_view *service);

#define COUNTER_REF(pointer)                                                \
    _Generic((pointer), struct counter_ref *: (pointer))

#define COUNTER_IMPORT(pointer, instance, dependency_flags)                 \
    {                                                                       \
        .interface_id = COUNTER_INTERFACE_ID,                               \
        .required_major = COUNTER_API_MAJOR,                                \
        .minimum_minor = COUNTER_API_MINOR,                                 \
        .provider_instance = (instance),                                    \
        .flags = (dependency_flags),                                        \
        .destination = COUNTER_REF(pointer),                                \
        .bind = counter_ref_bind                                            \
    }

#define COUNTER_EXPORT(api_pointer, context_pointer, instance)              \
    {                                                                       \
        .interface_id = COUNTER_INTERFACE_ID,                               \
        .major = COUNTER_API_MAJOR,                                         \
        .minor = COUNTER_API_MINOR,                                         \
        .instance_name = (instance),                                        \
        .api = _Generic((api_pointer),                                      \
            const struct counter_api_v1 *: (api_pointer)),                  \
        .context = (context_pointer)                                        \
    }

#define COUNTER_IMPORT_MAIN(pointer, dependency_flags)                      \
    COUNTER_IMPORT((pointer), PM_DEFAULT_INSTANCE_NAME, (dependency_flags))

#define COUNTER_EXPORT_MAIN(api_pointer, context_pointer)                   \
    COUNTER_EXPORT((api_pointer), (context_pointer),                        \
                   PM_DEFAULT_INSTANCE_NAME)

/* Возвращает значение счётчика через связанную ссылку. */
static inline uint32_t counter_get_value(const struct counter_ref *ref)
{
    return ref->api->get_value(ref->context);
}



/* Сбрасывает значение счётчика через связанную ссылку. */
static inline void counter_reset(const struct counter_ref *ref)
{
    ref->api->reset(ref->context);
}

#endif
