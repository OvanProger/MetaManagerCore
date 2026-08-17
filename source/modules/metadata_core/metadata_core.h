#ifndef METADATA_REGISTRY_API_H
#define METADATA_REGISTRY_API_H

#include "metacore/metadata.h"
#include "metacore/module_manager.h"

#define METADATA_REGISTRY_INTERFACE_ID "platform.metadata_registry"
#define METADATA_REGISTRY_API_MAJOR 1u
#define METADATA_REGISTRY_API_MINOR 0u

struct metadata_registry_api_v1 {
    size_t struct_size;
    struct metadata_object *(*add_object)(void *, const char *, const char *, const char *);
    int (*add_bool)(void *, struct metadata_object *, const char *, bool *, const bool *, unsigned);
    int (*add_i32)(void *, struct metadata_object *, const char *, int32_t *, const bool *, int32_t, int32_t, unsigned);
    int (*add_u32)(void *, struct metadata_object *, const char *, uint32_t *, const bool *, uint32_t, uint32_t, unsigned);
    int (*add_f64)(void *, struct metadata_object *, const char *, double *, const bool *, double, double, unsigned);
    int (*add_string)(void *, struct metadata_object *, const char *, char *, size_t, const bool *, unsigned);
    void (*print)(void *, FILE *);
};

struct metadata_registry_ref {
    const struct metadata_registry_api_v1 *api;
    void *context;
};

/* Проверяет сервис реестра метаданных и заполняет типизированную ссылку. */
int metadata_registry_ref_bind(void *destination, const struct pm_service_view *service);

/*
 * _Generic оставляет в результате исходный указатель, но не имеет default-ветки.
 * Поэтому передать поле другого интерфейсного типа сюда невозможно.
 */
#define METADATA_REGISTRY_REF(pointer)                                           \
    _Generic((pointer), struct metadata_registry_ref *: (pointer))

#define METADATA_REGISTRY_IMPORT(pointer, instance, dependency_flags)            \
    {                                                                       \
        .interface_id = METADATA_REGISTRY_INTERFACE_ID,                          \
        .required_major = METADATA_REGISTRY_API_MAJOR,                           \
        .minimum_minor = METADATA_REGISTRY_API_MINOR,                            \
        .provider_instance = (instance),                                    \
        .flags = (dependency_flags),                                        \
        .destination = METADATA_REGISTRY_REF(pointer),                           \
        .bind = metadata_registry_ref_bind                                       \
    }

#define METADATA_REGISTRY_EXPORT(api_pointer, context_pointer, instance)         \
    {                                                                       \
        .interface_id = METADATA_REGISTRY_INTERFACE_ID,                          \
        .major = METADATA_REGISTRY_API_MAJOR,                                    \
        .minor = METADATA_REGISTRY_API_MINOR,                                    \
        .instance_name = (instance),                                        \
        .api = _Generic((api_pointer),                                      \
            const struct metadata_registry_api_v1 *: (api_pointer)),             \
        .context = (context_pointer)                                        \
    }

/* Типовой singleton-экземпляр: строка "main" не дублируется в модулях. */
#define METADATA_REGISTRY_IMPORT_MAIN(pointer, dependency_flags)                 \
    METADATA_REGISTRY_IMPORT((pointer), PM_DEFAULT_INSTANCE_NAME,                \
                        (dependency_flags))

#define METADATA_REGISTRY_EXPORT_MAIN(api_pointer, context_pointer)              \
    METADATA_REGISTRY_EXPORT((api_pointer), (context_pointer),                   \
                        PM_DEFAULT_INSTANCE_NAME)

/* Сообщает, был ли реестр метаданных успешно связан с потребителем. */
static inline bool metadata_registry_ref_is_bound(const struct metadata_registry_ref *ref)
{
    return ref != NULL && ref->api != NULL;
}

#endif
