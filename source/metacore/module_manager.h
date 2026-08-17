#ifndef PM_MODULE_MANAGER_H
#define PM_MODULE_MANAGER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define PM_DESCRIPTOR_MAGIC UINT32_C(0x504D4F44)
#define PM_DESCRIPTOR_ABI   UINT16_C(1)
#define PM_DEFAULT_INSTANCE_NAME "main"

enum pm_status {
    PM_OK = 0,
    PM_ERR_ARGUMENT,
    PM_ERR_MEMORY,
    PM_ERR_DESCRIPTOR,
    PM_ERR_DUPLICATE,
    PM_ERR_NOT_FOUND,
    PM_ERR_AMBIGUOUS,
    PM_ERR_VERSION,
    PM_ERR_BIND,
    PM_ERR_CYCLE,
    PM_ERR_LIFECYCLE,
    PM_ERR_STATE
};

enum pm_phase {
    PM_PHASE_RUN,
    PM_PHASE_REPORT,
    PM_PHASE_COUNT
};

/* Чем выше уровень, тем подробнее вывод. NULL-поток полностью отключает лог. */
enum pm_log_level {
    PM_LOG_ERROR,
    PM_LOG_INFO,
    PM_LOG_DEBUG
};

enum pm_dependency_flags {
    PM_DEP_REQUIRED     = 1u << 0,
    PM_DEP_OPTIONAL     = 1u << 1,
    PM_DEP_INIT_BEFORE  = 1u << 2,
    PM_DEP_START_BEFORE = 1u << 3
};

struct pm_service_view {
    const char *interface_id;
    uint16_t major;
    uint16_t minor;
    const char *instance_name;
    const void *api;
    void *context;
};

typedef int (*pm_bind_fn)(void *destination, const struct pm_service_view *service);

struct pm_export_desc {
    const char *interface_id;
    uint16_t major;
    uint16_t minor;
    const char *instance_name;
    const void *api;
    void *context;
};

struct pm_import_desc {
    const char *interface_id;
    uint16_t required_major;
    uint16_t minimum_minor;
    const char *provider_instance;
    unsigned flags;
    void *destination;
    pm_bind_fn bind;
};

struct pm_order_desc {
    enum pm_phase phase;
    const char *after_module_id;
};

struct pm_lifecycle {
    int (*init)(void *instance);
    int (*start)(void *instance);
    int (*step)(void *instance, enum pm_phase phase);
    void (*stop)(void *instance);
    void (*deinit)(void *instance);
};

struct pm_module_desc {
    uint32_t magic;
    uint16_t descriptor_abi;
    const char *module_id;
    const char *module_name;
    bool default_enabled;
    unsigned phase_mask;

    const struct pm_export_desc *exports;
    size_t export_count;
    const struct pm_import_desc *imports;
    size_t import_count;
    const struct pm_order_desc *ordering;
    size_t ordering_count;

    const struct pm_lifecycle *lifecycle;
    void *instance;
};

struct pm_manager;

/* Создаёт менеджер модулей с настройками журнала по умолчанию. */
struct pm_manager *pm_manager_create(void);

/* Останавливает модули и освобождает менеджер. */
void pm_manager_destroy(struct pm_manager *manager);

/* Настраивает поток и уровень диагностических сообщений. */
void pm_manager_set_log(
    struct pm_manager *manager,
    FILE *stream,
    enum pm_log_level level);

/* Обнаруживает описатели модулей без вызова пользовательской логики. */
enum pm_status pm_manager_discover_linker_modules(struct pm_manager *manager);

/* Включает или выключает обнаруженный модуль. */
enum pm_status pm_manager_enable(struct pm_manager *manager, const char *module_id, bool enabled);

/* Сопоставляет обязательные и необязательные импорты с экспортами. */
enum pm_status pm_manager_resolve(struct pm_manager *manager);

/* Строит планы жизненного цикла и рабочих фаз. */
enum pm_status pm_manager_build_plans(struct pm_manager *manager);

/* Передаёт потребителям API и контексты найденных поставщиков. */
enum pm_status pm_manager_bind_all(struct pm_manager *manager);

/* Инициализирует включённые модули в рассчитанном порядке. */
enum pm_status pm_manager_init_all(struct pm_manager *manager);

/* Запускает инициализированные модули в рассчитанном порядке. */
enum pm_status pm_manager_start_all(struct pm_manager *manager);

/* Выполняет один проход указанной рабочей фазы. */
enum pm_status pm_manager_execute_phase(struct pm_manager *manager, enum pm_phase phase);

/* Останавливает запущенные модули в обратном порядке. */
void pm_manager_stop_all(struct pm_manager *manager);

/* Деинициализирует модули в обратном порядке. */
void pm_manager_deinit_all(struct pm_manager *manager);

/* Возвращает текст последней ошибки менеджера. */
const char *pm_manager_last_error(const struct pm_manager *manager);

/* Печатает обнаруженные модули и их состояние. */
void pm_manager_print_modules(const struct pm_manager *manager, FILE *stream);

/* Печатает рассчитанные планы выполнения. */
void pm_manager_print_plans(const struct pm_manager *manager, FILE *stream);

#define PM_PHASE_BIT(phase) (1u << (unsigned)(phase))
#define PM_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

/*
 * В секции находятся указатели одинакового размера. Это упрощает обход и
 * исключает зависимость от padding разных описателей.
 */
#if defined(__GNUC__)
#define PM_REGISTER_MODULE(descriptor)                                      \
    static const struct pm_module_desc * const                              \
        pm_registered_##descriptor                                          \
        __attribute__((section("pm_modules"), used,                        \
                       aligned(sizeof(void *)))) = &(descriptor)
#else
#error "Демонстрационный механизм linker sections требует GCC/Clang"
#endif

#endif
