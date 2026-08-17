#include "modules/example_randomizer/example_randomizer.h"
#include "metacore/module_manager.h"

#ifdef _WIN32
#include <locale.h>
#include <windows.h>
#endif

#include <stdio.h>

/* Печатает причину ошибки менеджера и превращает статус в обычный код C. */
static int check(struct pm_manager *manager, enum pm_status status,
                 const char *operation)
{
    if (status == PM_OK)
        return 0;
    fprintf(stderr, "Ошибка %s: %s\n", operation,
            pm_manager_last_error(manager));
    return -1;
}



/* Инициализирует MetaCore и вручную запускает один проход модуля randomizer. */
int main(void)
{
    struct pm_manager *manager;
    int result = 1;

#ifdef _WIN32
    /* Имена и строковые значения примера записаны в исходниках как UTF-8. */
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    setlocale(LC_ALL, ".UTF-8");
#endif

    manager = pm_manager_create();
    if (manager == NULL) {
        fputs("Не удалось создать менеджер модулей\n", stderr);
        return 1;
    }

    /*
     * Типовая последовательность запуска MetaCore:
     * 1. найти зарегистрированные через linker section модули;
     * 2. разрешить их импорты и экспорты и построить порядок запуска;
     * 3. связать интерфейсы, инициализировать и запустить модули.
     */
    if (check(manager, pm_manager_discover_linker_modules(manager),
              "обнаружения модулей") != 0 ||
        check(manager, pm_manager_resolve(manager),
              "разрешения зависимостей") != 0 ||
        check(manager, pm_manager_build_plans(manager),
              "построения планов") != 0 ||
        check(manager, pm_manager_bind_all(manager),
              "связывания интерфейсов") != 0 ||
        check(manager, pm_manager_init_all(manager),
              "инициализации") != 0 ||
        check(manager, pm_manager_start_all(manager),
              "запуска") != 0)
        goto cleanup;

    puts("\nОдноразовый ручной вызов example.randomizer:");
    if (manual_process() != 0) {
        fputs("Ошибка ручной обработки\n", stderr);
        goto cleanup;
    }
    result = 0;

cleanup:
    /* destroy сам вызывает stop/deinit в корректном обратном порядке. */
    pm_manager_destroy(manager);
    return result;
}
