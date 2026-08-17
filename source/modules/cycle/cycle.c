#include "metacore/module_manager.h"
#include "cycle.h"
#include "modules/counter/counter.h"

#include <string.h>

/*
 * Эти модули выключены по умолчанию. Ключ --cycle включает их и показывает,
 * что менеджер выводит не только факт цикла, но и интерфейсы на его рёбрах.
 */
struct cycle_ref {
    const void *api;
    void *context;
};

/* Сохраняет сервис тестовой зависимости в упрощённой ссылке. */
static int cycle_bind(void *destination, const struct pm_service_view *service)
{
    struct cycle_ref *ref = destination;
    ref->api = service->api;
    ref->context = service->context;
    return 0;
}



/* Предоставляет пустую инициализацию для тестовых модулей цикла. */
static int cycle_noop(void *instance)
{
    (void)instance;
    return 0;
}

static const int cycle_api_a;
static const int cycle_api_b;
static struct cycle_ref cycle_a_import;
static struct cycle_ref cycle_b_import;

static const struct pm_export_desc cycle_a_exports[] = {
    { "demo.cycle.a", 1u, 0u, "main", &cycle_api_a, NULL }
};

static const struct pm_import_desc cycle_a_imports[] = {
    { "demo.cycle.b", 1u, 0u, "main",
      PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE, &cycle_a_import, cycle_bind }
};

static const struct pm_export_desc cycle_b_exports[] = {
    { "demo.cycle.b", 1u, 0u, "main", &cycle_api_b, NULL }
};

static const struct pm_import_desc cycle_b_imports[] = {
    { "demo.cycle.a", 1u, 0u, "main",
      PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE, &cycle_b_import, cycle_bind }
};

static const struct pm_lifecycle cycle_lifecycle = { .init = cycle_noop };

static const struct pm_module_desc cycle_a_module = {
    PM_DESCRIPTOR_MAGIC, PM_DESCRIPTOR_ABI,
    "demo.cycle_a", "Тестовый цикл A", false, 0u,
    cycle_a_exports, PM_ARRAY_COUNT(cycle_a_exports),
    cycle_a_imports, PM_ARRAY_COUNT(cycle_a_imports),
    NULL, 0u, &cycle_lifecycle, NULL
};

static const struct pm_module_desc cycle_b_module = {
    PM_DESCRIPTOR_MAGIC, PM_DESCRIPTOR_ABI,
    "demo.cycle_b", "Тестовый цикл B", false, 0u,
    cycle_b_exports, PM_ARRAY_COUNT(cycle_b_exports),
    cycle_b_imports, PM_ARRAY_COUNT(cycle_b_imports),
    NULL, 0u, &cycle_lifecycle, NULL
};

PM_REGISTER_MODULE(cycle_a_module);
PM_REGISTER_MODULE(cycle_b_module);

/* Выключенный тест подробной диагностики ошибочного instance_name. */
static struct counter_ref missing_instance_ref;

static const struct pm_import_desc missing_instance_imports[] = {
    COUNTER_IMPORT(&missing_instance_ref, "missing", PM_DEP_REQUIRED)
};

static const struct pm_module_desc missing_instance_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "test.missing_instance",
    .module_name = "Тест отсутствующего экземпляра",
    .default_enabled = false,
    .imports = missing_instance_imports,
    .import_count = PM_ARRAY_COUNT(missing_instance_imports),
    .lifecycle = &cycle_lifecycle
};

PM_REGISTER_MODULE(missing_instance_module);
