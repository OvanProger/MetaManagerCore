#include "module_manager.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

enum pm_module_state {
    MODULE_DISCOVERED,
    MODULE_RESOLVED,
    MODULE_BOUND,
    MODULE_INITIALIZED,
    MODULE_STARTED,
    MODULE_STOPPED
};

struct pm_module_record {
    const struct pm_module_desc *desc;
    bool enabled;
    enum pm_module_state state;
    ptrdiff_t *providers;
};

struct pm_plan {
    size_t *indices;
    size_t count;
};

struct pm_manager {
    struct pm_module_record *modules;
    size_t module_count;
    size_t module_capacity;
    struct pm_plan init_plan;
    struct pm_plan start_plan;
    struct pm_plan phase_plans[PM_PHASE_COUNT];
    FILE *log_stream;
    enum pm_log_level log_level;
    char last_error[768];
};

struct pm_graph {
    unsigned char *edges;
    const char **reasons;
    bool *included;
    size_t count;
};

/* Возвращает короткое текстовое имя уровня журнала. */
static const char *log_level_name(enum pm_log_level level)
{
    switch (level) {
    case PM_LOG_ERROR: return "ERROR";
    case PM_LOG_INFO: return "INFO";
    case PM_LOG_DEBUG: return "DEBUG";
    }
    return "UNKNOWN";
}



/* Записывает форматированное сообщение в настроенный журнал менеджера. */
static void pm_log(struct pm_manager *manager, enum pm_log_level level,
                   const char *format, ...)
{
    va_list arguments;

    if (manager == NULL || manager->log_stream == NULL || level > manager->log_level)
        return;
    fprintf(manager->log_stream, "[MODULE][%s] ", log_level_name(level));
    va_start(arguments, format);
    (void)vfprintf(manager->log_stream, format, arguments);
    va_end(arguments);
    fputc('\n', manager->log_stream);
    fflush(manager->log_stream);
}



/* Сохраняет описание ошибки, пишет его в журнал и возвращает заданный статус. */
static enum pm_status fail(struct pm_manager *manager, enum pm_status status,
                           const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    (void)vsnprintf(manager->last_error, sizeof(manager->last_error), format, arguments);
    va_end(arguments);
    pm_log(manager, PM_LOG_ERROR, "%s", manager->last_error);
    return status;
}



/* Дописывает текст к уже сформированному сообщению об ошибке. */
static void append_last_error(struct pm_manager *manager, const char *format, ...)
{
    size_t used = strlen(manager->last_error);
    va_list arguments;

    if (used >= sizeof(manager->last_error) - 1u)
        return;
    va_start(arguments, format);
    (void)vsnprintf(manager->last_error + used,
                    sizeof(manager->last_error) - used, format, arguments);
    va_end(arguments);
}



/* Возвращает читаемое имя фазы выполнения. */
static const char *phase_name(enum pm_phase phase)
{
    switch (phase) {
    case PM_PHASE_RUN: return "RUN";
    case PM_PHASE_REPORT: return "REPORT";
    case PM_PHASE_COUNT: break;
    }
    return "UNKNOWN";
}



/* Ищет модуль по уникальному идентификатору и возвращает его индекс. */
static ptrdiff_t find_module(const struct pm_manager *manager, const char *module_id,
                             bool enabled_only)
{
    size_t index;

    for (index = 0u; index < manager->module_count; ++index) {
        if ((!enabled_only || manager->modules[index].enabled) &&
            strcmp(manager->modules[index].desc->module_id, module_id) == 0)
            return (ptrdiff_t)index;
    }
    return -1;
}



/* Увеличивает массив записей модулей, когда текущей ёмкости недостаточно. */
static int reserve_modules(struct pm_manager *manager)
{
    size_t capacity;
    void *memory;

    if (manager->module_count < manager->module_capacity)
        return 0;
    capacity = manager->module_capacity == 0u ? 8u : manager->module_capacity * 2u;
    memory = realloc(manager->modules, capacity * sizeof(*manager->modules));
    if (memory == NULL)
        return -1;
    manager->modules = memory;
    manager->module_capacity = capacity;
    return 0;
}



/* Проверяет описатель и добавляет один обнаруженный модуль в менеджер. */
static enum pm_status discover_one(struct pm_manager *manager,
                                   const struct pm_module_desc *descriptor)
{
    struct pm_module_record *record;
    size_t index;

    if (descriptor == NULL || descriptor->magic != PM_DESCRIPTOR_MAGIC ||
        descriptor->descriptor_abi != PM_DESCRIPTOR_ABI ||
        descriptor->module_id == NULL || descriptor->module_name == NULL ||
        descriptor->lifecycle == NULL ||
        (descriptor->export_count > 0u && descriptor->exports == NULL) ||
        (descriptor->import_count > 0u && descriptor->imports == NULL) ||
        (descriptor->ordering_count > 0u && descriptor->ordering == NULL))
        return fail(manager, PM_ERR_DESCRIPTOR, "Некорректный описатель модуля");
    for (index = 0u; index < descriptor->export_count; ++index) {
        const struct pm_export_desc *item = &descriptor->exports[index];
        if (item->interface_id == NULL || item->instance_name == NULL || item->api == NULL)
            return fail(manager, PM_ERR_DESCRIPTOR,
                        "%s: некорректный экспорт с индексом %zu",
                        descriptor->module_id, index);
    }
    for (index = 0u; index < descriptor->import_count; ++index) {
        const struct pm_import_desc *item = &descriptor->imports[index];
        if (item->interface_id == NULL || item->destination == NULL || item->bind == NULL)
            return fail(manager, PM_ERR_DESCRIPTOR,
                        "%s: некорректный импорт с индексом %zu",
                        descriptor->module_id, index);
    }
    if (find_module(manager, descriptor->module_id, false) >= 0)
        return fail(manager, PM_ERR_DUPLICATE, "Повторный module_id: %s", descriptor->module_id);
    if (reserve_modules(manager) != 0)
        return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для реестра модулей");
    record = &manager->modules[manager->module_count++];
    memset(record, 0, sizeof(*record));
    record->desc = descriptor;
    record->enabled = descriptor->default_enabled;
    record->state = MODULE_DISCOVERED;
    pm_log(manager, PM_LOG_INFO,
           "Обнаружен модуль: id=%s, name=\"%s\", enabled=%s, exports=%zu, imports=%zu",
           descriptor->module_id, descriptor->module_name,
           descriptor->default_enabled ? "yes" : "no",
           descriptor->export_count, descriptor->import_count);
    return PM_OK;
}



/* Создаёт менеджер модулей с журналом уровня INFO, направленным в stdout. */
struct pm_manager *pm_manager_create(void)
{
    struct pm_manager *manager = calloc(1u, sizeof(struct pm_manager));
    if (manager != NULL) {
        manager->log_stream = stdout;
        manager->log_level = PM_LOG_INFO;
    }
    return manager;
}



/* Настраивает поток и максимальную подробность диагностического журнала. */
void pm_manager_set_log(struct pm_manager *manager, FILE *stream, enum pm_log_level level)
{
    if (manager == NULL)
        return;
    manager->log_stream = stream;
    manager->log_level = level;
}



/* Останавливает модули и освобождает все ресурсы менеджера. */
void pm_manager_destroy(struct pm_manager *manager)
{
    size_t index;

    if (manager == NULL)
        return;
    pm_manager_stop_all(manager);
    pm_manager_deinit_all(manager);
    for (index = 0u; index < manager->module_count; ++index)
        free(manager->modules[index].providers);
    free(manager->init_plan.indices);
    free(manager->start_plan.indices);
    for (index = 0u; index < PM_PHASE_COUNT; ++index)
        free(manager->phase_plans[index].indices);
    free(manager->modules);
    free(manager);
}



/* GNU ld создаёт эти границы для секции с именем, допустимым как C identifier. */
extern const struct pm_module_desc * const __start_pm_modules[];
extern const struct pm_module_desc * const __stop_pm_modules[];

/* Обнаруживает все описатели, зарегистрированные в секции pm_modules. */
enum pm_status pm_manager_discover_linker_modules(struct pm_manager *manager)
{
    const struct pm_module_desc * const *cursor;
    enum pm_status status;
    size_t enabled_count = 0u;
    size_t index;

    if (manager == NULL)
        return PM_ERR_ARGUMENT;
    pm_log(manager, PM_LOG_INFO, "Начато обнаружение модулей в секции pm_modules");
    for (cursor = __start_pm_modules; cursor < __stop_pm_modules; ++cursor) {
        status = discover_one(manager, *cursor);
        if (status != PM_OK)
            return status;
    }
    if (manager->module_count == 0u)
        return fail(manager, PM_ERR_NOT_FOUND, "Секция pm_modules пуста");
    for (index = 0u; index < manager->module_count; ++index)
        if (manager->modules[index].enabled)
            ++enabled_count;
    pm_log(manager, PM_LOG_INFO,
           "Обнаружение завершено: всего=%zu, включено=%zu, выключено=%zu",
           manager->module_count, enabled_count, manager->module_count - enabled_count);
    return PM_OK;
}



/* Включает или выключает обнаруженный модуль до разрешения зависимостей. */
enum pm_status pm_manager_enable(struct pm_manager *manager, const char *module_id, bool enabled)
{
    ptrdiff_t index;

    if (manager == NULL || module_id == NULL)
        return PM_ERR_ARGUMENT;
    index = find_module(manager, module_id, false);
    if (index < 0)
        return fail(manager, PM_ERR_NOT_FOUND, "Модуль %s не обнаружен", module_id);
    manager->modules[(size_t)index].enabled = enabled;
    pm_log(manager, PM_LOG_INFO, "Состояние модуля изменено: id=%s, enabled=%s",
           module_id, enabled ? "yes" : "no");
    return PM_OK;
}



/* Проверяет соответствие экспорта требованиям одного импорта. */
static bool export_matches(const struct pm_export_desc *export_desc,
                           const struct pm_import_desc *import_desc,
                           bool *wrong_version)
{
    const char *wanted_instance = import_desc->provider_instance;

    if (strcmp(export_desc->interface_id, import_desc->interface_id) != 0)
        return false;
    if (wanted_instance != NULL && wanted_instance[0] != '\0' &&
        strcmp(export_desc->instance_name, wanted_instance) != 0)
        return false;
    if (export_desc->major != import_desc->required_major ||
        export_desc->minor < import_desc->minimum_minor) {
        *wrong_version = true;
        return false;
    }
    return true;
}



/* Формирует подробную ошибку разрешения с перечнем доступных поставщиков. */
static enum pm_status fail_import_resolution(
    struct pm_manager *manager,
    enum pm_status status,
    size_t consumer_index,
    const struct pm_import_desc *import_desc,
    const char *reason)
{
    size_t module_index;
    size_t candidate_count = 0u;
    const char *wanted_instance = import_desc->provider_instance;

    (void)snprintf(
        manager->last_error, sizeof(manager->last_error),
        "%s: %s; interface=%s, instance=%s, required_version=%u.%u; available=",
        manager->modules[consumer_index].desc->module_id,
        reason,
        import_desc->interface_id,
        wanted_instance == NULL || wanted_instance[0] == '\0' ? "<any>" : wanted_instance,
        (unsigned)import_desc->required_major,
        (unsigned)import_desc->minimum_minor);

    for (module_index = 0u; module_index < manager->module_count; ++module_index) {
        const struct pm_module_desc *module = manager->modules[module_index].desc;
        size_t export_index;
        if (!manager->modules[module_index].enabled)
            continue;
        for (export_index = 0u; export_index < module->export_count; ++export_index) {
            const struct pm_export_desc *candidate = &module->exports[export_index];
            if (strcmp(candidate->interface_id, import_desc->interface_id) != 0)
                continue;
            append_last_error(manager, "%s%s/%s@%u.%u",
                              candidate_count == 0u ? "" : ", ",
                              module->module_id,
                              candidate->instance_name,
                              (unsigned)candidate->major,
                              (unsigned)candidate->minor);
            ++candidate_count;
        }
    }
    if (candidate_count == 0u)
        append_last_error(manager, "<none>");
    pm_log(manager, PM_LOG_ERROR, "%s", manager->last_error);
    return status;
}



/* Находит единственного совместимого поставщика для одного импорта. */
static enum pm_status resolve_import(struct pm_manager *manager, size_t consumer_index,
                                     size_t import_index)
{
    const struct pm_import_desc *import_desc =
        &manager->modules[consumer_index].desc->imports[import_index];
    ptrdiff_t provider = -1;
    size_t module_index;
    size_t matches = 0u;
    bool wrong_version = false;

    for (module_index = 0u; module_index < manager->module_count; ++module_index) {
        const struct pm_module_desc *module = manager->modules[module_index].desc;
        size_t export_index;
        if (!manager->modules[module_index].enabled)
            continue;
        for (export_index = 0u; export_index < module->export_count; ++export_index) {
            if (export_matches(&module->exports[export_index], import_desc, &wrong_version)) {
                provider = (ptrdiff_t)module_index;
                ++matches;
            }
        }
    }
    if (matches > 1u)
        return fail_import_resolution(manager, PM_ERR_AMBIGUOUS, consumer_index,
                                      import_desc, "найдено несколько поставщиков");
    if (matches == 0u) {
        if ((import_desc->flags & PM_DEP_OPTIONAL) != 0u) {
            pm_log(manager, PM_LOG_DEBUG,
                   "Необязательный интерфейс отсутствует: module=%s, interface=%s, instance=%s",
                   manager->modules[consumer_index].desc->module_id,
                   import_desc->interface_id,
                   import_desc->provider_instance == NULL ? "<any>" :
                                                            import_desc->provider_instance);
            return PM_OK;
        }
        if (wrong_version)
            return fail_import_resolution(manager, PM_ERR_VERSION, consumer_index,
                                          import_desc, "нет совместимой версии");
        return fail_import_resolution(manager, PM_ERR_NOT_FOUND, consumer_index,
                                      import_desc, "обязательный сервис не найден");
    }
    manager->modules[consumer_index].providers[import_index] = provider;
    pm_log(manager, PM_LOG_INFO, "Связь разрешена: %s requires %s -> %s/%s",
           manager->modules[consumer_index].desc->module_id,
           import_desc->interface_id,
           manager->modules[(size_t)provider].desc->module_id,
           import_desc->provider_instance == NULL ? "" : import_desc->provider_instance);
    return PM_OK;
}



/* Разрешает импорты всех включённых модулей и сохраняет найденные связи. */
enum pm_status pm_manager_resolve(struct pm_manager *manager)
{
    size_t module_index;

    if (manager == NULL)
        return PM_ERR_ARGUMENT;
    pm_log(manager, PM_LOG_INFO, "Начато разрешение зависимостей");
    for (module_index = 0u; module_index < manager->module_count; ++module_index) {
        struct pm_module_record *record = &manager->modules[module_index];
        size_t import_index;
        if (!record->enabled)
            continue;
        if (record->desc->import_count > 0u) {
            record->providers = malloc(record->desc->import_count * sizeof(*record->providers));
            if (record->providers == NULL)
                return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для связей %s",
                            record->desc->module_id);
            for (import_index = 0u; import_index < record->desc->import_count; ++import_index)
                record->providers[import_index] = -1;
        }
        for (import_index = 0u; import_index < record->desc->import_count; ++import_index) {
            enum pm_status status = resolve_import(manager, module_index, import_index);
            if (status != PM_OK)
                return status;
        }
        record->state = MODULE_RESOLVED;
    }
    pm_log(manager, PM_LOG_INFO, "Все обязательные зависимости разрешены");
    return PM_OK;
}



/* Создаёт пустой ориентированный граф заданного размера. */
static struct pm_graph graph_create(size_t count)
{
    struct pm_graph graph;
    graph.count = count;
    graph.edges = calloc(count * count, sizeof(*graph.edges));
    graph.reasons = calloc(count * count, sizeof(*graph.reasons));
    graph.included = calloc(count, sizeof(*graph.included));
    return graph;
}



/* Освобождает память, занятую графом зависимостей. */
static void graph_destroy(struct pm_graph *graph)
{
    free(graph->edges);
    free(graph->reasons);
    free(graph->included);
    memset(graph, 0, sizeof(*graph));
}



/* Добавляет направленную связь и сохраняет пояснение её происхождения. */
static void graph_add_edge(struct pm_graph *graph, size_t from, size_t to, const char *reason)
{
    graph->edges[from * graph->count + to] = 1u;
    graph->reasons[from * graph->count + to] = reason;
}



/* Обходит граф в глубину и записывает найденный цикл в сообщение об ошибке. */
static bool cycle_dfs(struct pm_manager *manager, const struct pm_graph *graph,
                      size_t node, unsigned char *colors, size_t *stack, size_t depth)
{
    size_t next;
    colors[node] = 1u;
    stack[depth] = node;
    for (next = 0u; next < graph->count; ++next) {
        size_t begin;
        if (graph->edges[node * graph->count + next] == 0u || !graph->included[next])
            continue;
        if (colors[next] == 0u && cycle_dfs(manager, graph, next, colors, stack, depth + 1u))
            return true;
        if (colors[next] == 1u) {
            size_t used;
            int written;
            for (begin = 0u; begin <= depth && stack[begin] != next; ++begin) { }
            used = (size_t)snprintf(manager->last_error, sizeof(manager->last_error),
                                    "Обнаружен цикл: ");
            for (; begin <= depth; ++begin) {
                size_t from = stack[begin];
                size_t to = begin == depth ? next : stack[begin + 1u];
                const char *reason = graph->reasons[from * graph->count + to];
                written = snprintf(manager->last_error + used,
                                   sizeof(manager->last_error) - used,
                                   "%s --[%s]--> ",
                                   manager->modules[from].desc->module_id,
                                   reason == NULL ? "order" : reason);
                if (written > 0)
                    used += (size_t)written;
                if (used >= sizeof(manager->last_error))
                    break;
            }
            if (used < sizeof(manager->last_error))
                (void)snprintf(manager->last_error + used,
                               sizeof(manager->last_error) - used, "%s",
                               manager->modules[next].desc->module_id);
            return true;
        }
    }
    colors[node] = 2u;
    return false;
}



/* Запускает диагностику цикла и возвращает соответствующий статус менеджера. */
static enum pm_status report_cycle(struct pm_manager *manager, const struct pm_graph *graph)
{
    unsigned char *colors = calloc(graph->count, sizeof(*colors));
    size_t *stack = malloc(graph->count * sizeof(*stack));
    size_t index;

    if (colors == NULL || stack == NULL) {
        free(colors);
        free(stack);
        return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для диагностики цикла");
    }
    for (index = 0u; index < graph->count; ++index) {
        if (graph->included[index] && colors[index] == 0u &&
            cycle_dfs(manager, graph, index, colors, stack, 0u)) {
            free(colors);
            free(stack);
            pm_log(manager, PM_LOG_ERROR, "%s", manager->last_error);
            return PM_ERR_CYCLE;
        }
    }
    free(colors);
    free(stack);
    return fail(manager, PM_ERR_CYCLE, "Обнаружен цикл зависимостей");
}



/* Строит линейный план выполнения с помощью топологической сортировки. */
static enum pm_status topological_sort(struct pm_manager *manager,
                                       const struct pm_graph *graph,
                                       struct pm_plan *plan)
{
    size_t *indegree = calloc(graph->count, sizeof(*indegree));
    bool *emitted = calloc(graph->count, sizeof(*emitted));
    size_t included_count = 0u;
    size_t output_count = 0u;
    size_t from, to;

    if (indegree == NULL || emitted == NULL) {
        free(indegree);
        free(emitted);
        return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для сортировки графа");
    }
    for (from = 0u; from < graph->count; ++from) {
        if (!graph->included[from])
            continue;
        ++included_count;
        for (to = 0u; to < graph->count; ++to)
            if (graph->included[to] && graph->edges[from * graph->count + to] != 0u)
                ++indegree[to];
    }
    free(plan->indices);
    plan->indices = malloc(included_count * sizeof(*plan->indices));
    if (included_count > 0u && plan->indices == NULL) {
        free(indegree);
        free(emitted);
        return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для плана выполнения");
    }
    while (output_count < included_count) {
        ptrdiff_t selected = -1;
        for (from = 0u; from < graph->count; ++from) {
            if (graph->included[from] && !emitted[from] && indegree[from] == 0u &&
                (selected < 0 || strcmp(manager->modules[from].desc->module_id,
                                       manager->modules[(size_t)selected].desc->module_id) < 0))
                selected = (ptrdiff_t)from;
        }
        if (selected < 0) {
            free(indegree);
            free(emitted);
            return report_cycle(manager, graph);
        }
        from = (size_t)selected;
        emitted[from] = true;
        plan->indices[output_count++] = from;
        for (to = 0u; to < graph->count; ++to)
            if (graph->edges[from * graph->count + to] != 0u)
                --indegree[to];
    }
    plan->count = output_count;
    free(indegree);
    free(emitted);
    return PM_OK;
}



/* Строит план стадии жизненного цикла по связям указанного типа. */
static enum pm_status build_lifecycle_plan(struct pm_manager *manager, unsigned dependency_flag,
                                           struct pm_plan *plan)
{
    struct pm_graph graph = graph_create(manager->module_count);
    size_t consumer;
    enum pm_status status;

    if (graph.edges == NULL || graph.reasons == NULL || graph.included == NULL) {
        graph_destroy(&graph);
        return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для графа lifecycle");
    }
    /*
     * Импорт API сам по себе не создаёт ребро. Ребро появляется только когда
     * потребитель явно требует готовности поставщика в данной lifecycle-фазе.
     */
    for (consumer = 0u; consumer < manager->module_count; ++consumer) {
        const struct pm_module_desc *module = manager->modules[consumer].desc;
        size_t import_index;
        graph.included[consumer] = manager->modules[consumer].enabled;
        if (!manager->modules[consumer].enabled)
            continue;
        for (import_index = 0u; import_index < module->import_count; ++import_index) {
            ptrdiff_t provider = manager->modules[consumer].providers[import_index];
            if (provider >= 0 && (module->imports[import_index].flags & dependency_flag) != 0u)
                graph_add_edge(&graph, (size_t)provider, consumer,
                               module->imports[import_index].interface_id);
        }
    }
    status = topological_sort(manager, &graph, plan);
    graph_destroy(&graph);
    return status;
}



/* Строит план рабочей фазы с учётом явных ограничений порядка. */
static enum pm_status build_phase_plan(struct pm_manager *manager, enum pm_phase phase,
                                       struct pm_plan *plan)
{
    struct pm_graph graph = graph_create(manager->module_count);
    size_t module_index;
    enum pm_status status;

    if (graph.edges == NULL || graph.reasons == NULL || graph.included == NULL) {
        graph_destroy(&graph);
        return fail(manager, PM_ERR_MEMORY, "Недостаточно памяти для графа фазы");
    }
    /* Порядок циклической фазы независим от графов init/start. */
    for (module_index = 0u; module_index < manager->module_count; ++module_index) {
        const struct pm_module_desc *module = manager->modules[module_index].desc;
        size_t order_index;
        graph.included[module_index] = manager->modules[module_index].enabled &&
            module->lifecycle->step != NULL && (module->phase_mask & PM_PHASE_BIT(phase)) != 0u;
        if (!graph.included[module_index])
            continue;
        for (order_index = 0u; order_index < module->ordering_count; ++order_index) {
            const struct pm_order_desc *order = &module->ordering[order_index];
            ptrdiff_t predecessor;
            if (order->phase != phase)
                continue;
            predecessor = find_module(manager, order->after_module_id, true);
            if (predecessor < 0 || !graph.included[(size_t)predecessor]) {
                graph_destroy(&graph);
                return fail(manager, PM_ERR_NOT_FOUND,
                            "%s: predecessor %s не участвует в фазе %s",
                            module->module_id, order->after_module_id, phase_name(phase));
            }
            graph_add_edge(&graph, (size_t)predecessor, module_index, "explicit after");
        }
    }
    status = topological_sort(manager, &graph, plan);
    graph_destroy(&graph);
    return status;
}



/* Печатает рассчитанный план выполнения в диагностический журнал. */
static void log_execution_plan(struct pm_manager *manager, const char *name,
                               const struct pm_plan *plan)
{
    size_t index;

    if (manager->log_stream == NULL || PM_LOG_INFO > manager->log_level)
        return;
    fprintf(manager->log_stream, "[MODULE][INFO] План %s: ", name);
    if (plan->count == 0u)
        fputs("<пусто>", manager->log_stream);
    for (index = 0u; index < plan->count; ++index) {
        if (index > 0u)
            fputs(" -> ", manager->log_stream);
        fputs(manager->modules[plan->indices[index]].desc->module_id,
              manager->log_stream);
    }
    fputc('\n', manager->log_stream);
    fflush(manager->log_stream);
}



/* Рассчитывает планы инициализации, запуска и всех рабочих фаз. */
enum pm_status pm_manager_build_plans(struct pm_manager *manager)
{
    enum pm_status status;
    enum pm_phase phase;

    if (manager == NULL)
        return PM_ERR_ARGUMENT;
    status = build_lifecycle_plan(manager, PM_DEP_INIT_BEFORE, &manager->init_plan);
    if (status != PM_OK)
        return status;
    status = build_lifecycle_plan(manager, PM_DEP_START_BEFORE, &manager->start_plan);
    if (status != PM_OK)
        return status;
    for (phase = PM_PHASE_RUN; phase < PM_PHASE_COUNT; ++phase) {
        status = build_phase_plan(manager, phase, &manager->phase_plans[phase]);
        if (status != PM_OK)
            return status;
    }
    log_execution_plan(manager, "INIT", &manager->init_plan);
    log_execution_plan(manager, "START", &manager->start_plan);
    log_execution_plan(manager, "RUN", &manager->phase_plans[PM_PHASE_RUN]);
    log_execution_plan(manager, "REPORT", &manager->phase_plans[PM_PHASE_REPORT]);
    return PM_OK;
}



/* Находит в выбранном поставщике экспорт, ранее сопоставленный импорту. */
static const struct pm_export_desc *find_resolved_export(
    const struct pm_module_desc *provider, const struct pm_import_desc *import_desc)
{
    size_t index;
    bool ignored = false;
    for (index = 0u; index < provider->export_count; ++index)
        if (export_matches(&provider->exports[index], import_desc, &ignored))
            return &provider->exports[index];
    return NULL;
}



/* Передаёт каждому импорту API и контекст найденного поставщика. */
enum pm_status pm_manager_bind_all(struct pm_manager *manager)
{
    size_t module_index;

    if (manager == NULL)
        return PM_ERR_ARGUMENT;
    for (module_index = 0u; module_index < manager->module_count; ++module_index) {
        struct pm_module_record *record = &manager->modules[module_index];
        size_t import_index;
        if (!record->enabled)
            continue;
        for (import_index = 0u; import_index < record->desc->import_count; ++import_index) {
            const struct pm_import_desc *import_desc = &record->desc->imports[import_index];
            ptrdiff_t provider_index = record->providers[import_index];
            const struct pm_export_desc *export_desc;
            struct pm_service_view view;
            if (provider_index < 0)
                continue;
            export_desc = find_resolved_export(manager->modules[(size_t)provider_index].desc,
                                                import_desc);
            if (export_desc == NULL)
                return fail(manager, PM_ERR_BIND, "%s: потерян resolved export %s",
                            record->desc->module_id, import_desc->interface_id);
            view.interface_id = export_desc->interface_id;
            view.major = export_desc->major;
            view.minor = export_desc->minor;
            view.instance_name = export_desc->instance_name;
            view.api = export_desc->api;
            view.context = export_desc->context;
            if (import_desc->bind(import_desc->destination, &view) != 0)
                return fail(manager, PM_ERR_BIND, "%s: binder отклонил %s",
                            record->desc->module_id, import_desc->interface_id);
            pm_log(manager, PM_LOG_DEBUG, "Интерфейс привязан: module=%s, interface=%s",
                   record->desc->module_id, import_desc->interface_id);
        }
        record->state = MODULE_BOUND;
    }
    pm_log(manager, PM_LOG_INFO, "Привязка интерфейсов завершена");
    return PM_OK;
}



/* Выполняет рассчитанный план инициализации либо запуска модулей. */
static enum pm_status execute_lifecycle_plan(struct pm_manager *manager,
                                             const struct pm_plan *plan, bool start)
{
    size_t plan_index;
    for (plan_index = 0u; plan_index < plan->count; ++plan_index) {
        struct pm_module_record *record = &manager->modules[plan->indices[plan_index]];
        int result = 0;
        if (start) {
            if (record->desc->lifecycle->start != NULL)
                result = record->desc->lifecycle->start(record->desc->instance);
            if (result == 0)
                record->state = MODULE_STARTED;
        } else {
            if (record->desc->lifecycle->init != NULL)
                result = record->desc->lifecycle->init(record->desc->instance);
            if (result == 0)
                record->state = MODULE_INITIALIZED;
        }
        if (result != 0)
            return fail(manager, PM_ERR_LIFECYCLE, "%s: ошибка %s (%d)",
                        record->desc->module_id, start ? "start" : "init", result);
        pm_log(manager, PM_LOG_DEBUG, "%s завершён: module=%s",
               start ? "start" : "init", record->desc->module_id);
    }
    pm_log(manager, PM_LOG_INFO, "Фаза %s завершена для %zu модулей",
           start ? "START" : "INIT", plan->count);
    return PM_OK;
}



/* Инициализирует все включённые модули в рассчитанном порядке. */
enum pm_status pm_manager_init_all(struct pm_manager *manager)
{
    return manager == NULL ? PM_ERR_ARGUMENT :
        execute_lifecycle_plan(manager, &manager->init_plan, false);
}



/* Запускает все инициализированные модули в рассчитанном порядке. */
enum pm_status pm_manager_start_all(struct pm_manager *manager)
{
    return manager == NULL ? PM_ERR_ARGUMENT :
        execute_lifecycle_plan(manager, &manager->start_plan, true);
}



/* Однократно выполняет указанную рабочую фазу для включённых модулей. */
enum pm_status pm_manager_execute_phase(struct pm_manager *manager, enum pm_phase phase)
{
    const struct pm_plan *plan;
    size_t index;

    if (manager == NULL || phase < PM_PHASE_RUN || phase >= PM_PHASE_COUNT)
        return PM_ERR_ARGUMENT;
    plan = &manager->phase_plans[phase];
    pm_log(manager, PM_LOG_DEBUG, "Начато выполнение фазы %s", phase_name(phase));
    for (index = 0u; index < plan->count; ++index) {
        struct pm_module_record *record = &manager->modules[plan->indices[index]];
        int result = record->desc->lifecycle->step(record->desc->instance, phase);
        if (result != 0)
            return fail(manager, PM_ERR_LIFECYCLE, "%s: ошибка фазы %s (%d)",
                        record->desc->module_id, phase_name(phase), result);
        pm_log(manager, PM_LOG_DEBUG, "step завершён: phase=%s, module=%s",
               phase_name(phase), record->desc->module_id);
    }
    return PM_OK;
}



/* Останавливает запущенные модули в обратном порядке. */
void pm_manager_stop_all(struct pm_manager *manager)
{
    size_t index;
    if (manager == NULL)
        return;
    for (index = manager->start_plan.count; index > 0u; --index) {
        struct pm_module_record *record = &manager->modules[manager->start_plan.indices[index - 1u]];
        if (record->state == MODULE_STARTED) {
            if (record->desc->lifecycle->stop != NULL)
                record->desc->lifecycle->stop(record->desc->instance);
            record->state = MODULE_STOPPED;
            pm_log(manager, PM_LOG_DEBUG, "stop завершён: module=%s",
                   record->desc->module_id);
        }
    }
}



/* Деинициализирует модули в порядке, обратном инициализации. */
void pm_manager_deinit_all(struct pm_manager *manager)
{
    size_t index;
    if (manager == NULL)
        return;
    for (index = manager->init_plan.count; index > 0u; --index) {
        struct pm_module_record *record = &manager->modules[manager->init_plan.indices[index - 1u]];
        if (record->state == MODULE_INITIALIZED || record->state == MODULE_STOPPED) {
            if (record->desc->lifecycle->deinit != NULL)
                record->desc->lifecycle->deinit(record->desc->instance);
            record->state = MODULE_BOUND;
            pm_log(manager, PM_LOG_DEBUG, "deinit завершён: module=%s",
                   record->desc->module_id);
        }
    }
}



/* Возвращает последнее диагностическое сообщение менеджера. */
const char *pm_manager_last_error(const struct pm_manager *manager)
{
    return manager == NULL ? "manager == NULL" : manager->last_error;
}



/* Печатает список обнаруженных модулей и их состояние. */
void pm_manager_print_modules(const struct pm_manager *manager, FILE *stream)
{
    size_t index;
    if (manager == NULL || stream == NULL)
        return;
    fprintf(stream, "Discovered modules: %zu\n", manager->module_count);
    for (index = 0u; index < manager->module_count; ++index)
        fprintf(stream, "  %-20s enabled=%s  %s\n",
                manager->modules[index].desc->module_id,
                manager->modules[index].enabled ? "yes" : "no ",
                manager->modules[index].desc->module_name);
}



/* Печатает один план выполнения в предоставленный поток. */
static void print_plan(const struct pm_manager *manager, FILE *stream,
                       const char *name, const struct pm_plan *plan)
{
    size_t index;
    fprintf(stream, "  %-8s: ", name);
    for (index = 0u; index < plan->count; ++index) {
        if (index > 0u)
            fputs(" -> ", stream);
        fputs(manager->modules[plan->indices[index]].desc->module_id, stream);
    }
    fputc('\n', stream);
}



/* Печатает все рассчитанные планы жизненного цикла и рабочих фаз. */
void pm_manager_print_plans(const struct pm_manager *manager, FILE *stream)
{
    if (manager == NULL || stream == NULL)
        return;
    fputs("Execution plans:\n", stream);
    print_plan(manager, stream, "init", &manager->init_plan);
    print_plan(manager, stream, "start", &manager->start_plan);
    print_plan(manager, stream, "RUN", &manager->phase_plans[PM_PHASE_RUN]);
    print_plan(manager, stream, "REPORT", &manager->phase_plans[PM_PHASE_REPORT]);
}
