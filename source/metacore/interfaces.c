#include "modules/counter/counter.h"
#include "modules/example_values/example_values.h"
#include "modules/metadata_core/metadata_core.h"

#include <string.h>

/* Проверяет сервис реестра метаданных и заполняет типизированную ссылку. */
int metadata_registry_ref_bind(void *destination, const struct pm_service_view *service)
{
    struct metadata_registry_ref *ref = destination;
    const struct metadata_registry_api_v1 *api;

    if (ref == NULL || service == NULL ||
        strcmp(service->interface_id, METADATA_REGISTRY_INTERFACE_ID) != 0 ||
        service->major != METADATA_REGISTRY_API_MAJOR ||
        service->api == NULL)
        return -1;
    api = service->api;
    /* struct_size позволяет безопасно расширять конец API в следующих minor-версиях. */
    if (api->struct_size < sizeof(*api))
        return -1;
    ref->api = api;
    ref->context = service->context;
    return 0;
}



/* Проверяет сервис счётчика и заполняет типизированную ссылку. */
int counter_ref_bind(void *destination, const struct pm_service_view *service)
{
    struct counter_ref *ref = destination;
    const struct counter_api_v1 *api;

    if (ref == NULL || service == NULL ||
        strcmp(service->interface_id, COUNTER_INTERFACE_ID) != 0 ||
        service->major != COUNTER_API_MAJOR ||
        service->api == NULL)
        return -1;
    api = service->api;
    if (api->struct_size < sizeof(*api))
        return -1;
    ref->api = api;
    ref->context = service->context;
    return 0;
}



/* Проверяет сервис демонстрационных значений и заполняет типизированную ссылку. */
int example_values_ref_bind(void *destination, const struct pm_service_view *service)
{
    struct example_values_ref *ref = destination;
    const struct example_values_api_v1 *api;

    if (ref == NULL || service == NULL ||
        strcmp(service->interface_id, EXAMPLE_VALUES_INTERFACE_ID) != 0 ||
        service->major != EXAMPLE_VALUES_API_MAJOR || service->api == NULL)
        return -1;
    api = service->api;
    if (api->struct_size < sizeof(*api))
        return -1;
    ref->api = api;
    ref->context = service->context;
    return 0;
}
