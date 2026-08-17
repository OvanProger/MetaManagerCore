#include "metacore/module_manager.h"

#ifdef _WIN32
#include <locale.h>
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>



// Проверяет результат операции менеджера и печатает диагностическое сообщение при ошибке.
static int check(struct pm_manager *manager, enum pm_status status, const char *operation)
{
    if (status == PM_OK)
        return 0;
    fprintf(stderr, "ERROR during %s: %s\n", operation, pm_manager_last_error(manager));
    return -1;
}



// Запускает жизненный цикл модулей, задаёт режимы демо и управляет диагностическим выводом.
int main(int argc, char **argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    setlocale(LC_ALL, ".UTF-8");
#endif

    struct pm_manager *manager = pm_manager_create();
    bool cycle_demo = argc > 1 && strcmp(argv[1], "--cycle") == 0;
    bool headless = argc > 1 && strcmp(argv[1], "--headless") == 0;
    bool missing_instance_demo =
        argc > 1 && strcmp(argv[1], "--missing-instance") == 0;
    unsigned cycle;
    int result = 1;

    if (manager == NULL) {
        fputs("Не удалось создать менеджер модулей\n", stderr);
        return 1;
    }
    if (check(manager, pm_manager_discover_linker_modules(manager), "discover") != 0)
        goto cleanup;

    if (cycle_demo) {
        if (check(manager, pm_manager_enable(manager, "demo.cycle_a", true), "enable A") != 0 ||
            check(manager, pm_manager_enable(manager, "demo.cycle_b", true), "enable B") != 0)
            goto cleanup;
    }
    if (headless) {
        /* В headless-режиме отключается только модуль консольного представления. */
        if (check(manager, pm_manager_enable(manager, "demo.console", false),
                  "disable console") != 0)
            goto cleanup;
    }
    if (missing_instance_demo &&
        check(manager, pm_manager_enable(manager, "test.missing_instance", true),
              "enable missing instance test") != 0)
        goto cleanup;
    if (check(manager, pm_manager_resolve(manager), "resolve") != 0) {
        if (missing_instance_demo)
            result = 0; /* Ожидаемая ошибка является успехом диагностического теста. */
        goto cleanup;
    }
    if (missing_instance_demo) {
        fputs("ОШИБКА: отсутствующий экземпляр не был обнаружен\n", stderr);
        goto cleanup;
    }
    if (check(manager, pm_manager_build_plans(manager), "build plans") != 0) {
        if (cycle_demo)
            result = 0; /* Для демонстрационного запуска найденный цикл является успехом. */
        goto cleanup;
    }
    if (cycle_demo) {
        fputs("ОШИБКА: тестовый цикл не был обнаружен\n", stderr);
        goto cleanup;
    }
    if (check(manager, pm_manager_bind_all(manager), "bind") != 0 ||
        check(manager, pm_manager_init_all(manager), "init") != 0 ||
        check(manager, pm_manager_start_all(manager), "start") != 0)
        goto cleanup;

    for (cycle = 0u; cycle < 5u; ++cycle)
        if (check(manager, pm_manager_execute_phase(manager, PM_PHASE_RUN), "RUN") != 0)
            goto cleanup;
    
    if (!headless &&
        check(manager, pm_manager_execute_phase(manager, PM_PHASE_REPORT), "REPORT") != 0)
        goto cleanup;
    result = 0;

cleanup:
    pm_manager_destroy(manager);
    return result;
}
