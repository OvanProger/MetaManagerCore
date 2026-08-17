#include "example_randomizer.h"
#include "modules/example_values/example_values.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* Второй модуль получает первый только через объявленный им интерфейс. */
struct randomizer_state {
    struct example_values_ref values;
};

static struct randomizer_state randomizer;

/* Инициализирует генератор псевдослучайных чисел текущим временем. */
static int randomizer_init(void *instance)
{
    (void)instance;
    srand((unsigned)time(NULL));
    return 0;
}



/*
 * Это не циклическая фаза менеджера, а намеренно открытая точка ручного вызова.
 * После инициализации системы example_2_main.c вызывает её ровно один раз.
 */
int manual_process(void)
{
    static const char *const words[] = {
        "альфа", "бета", "гамма", "дельта", "омега"
    };
    const struct example_values_api_v1 *api = randomizer.values.api;
    void *context = randomizer.values.context;
    int32_t signed_value;
    uint32_t unsigned_value;
    double float_value;
    size_t word_index;

    if (api == NULL)
        return -1; /* Менеджер ещё не выполнил bind_all(). */

    signed_value = (int32_t)(rand() % 2001) - 1000;
    unsigned_value = (uint32_t)(rand() % 2001);
    float_value = (double)(rand() % 20001) / 100.0 - 100.0;
    word_index = (size_t)rand() % PM_ARRAY_COUNT(words);

    if (api->set_bool(context, rand() % 2 != 0) != 0 ||
        api->set_i32(context, signed_value) != 0 ||
        api->set_u32(context, unsigned_value) != 0 ||
        api->set_f64(context, float_value) != 0 ||
        api->set_string(context, words[word_index]) != 0)
        return -1;

    /* Требуемый простой формат: имя параметра - значение. */
    printf("somebool - %s\n", api->get_bool(context) ? "true" : "false");
    printf("someint - %" PRId32 "\n", api->get_i32(context));
    printf("someuint - %" PRIu32 "\n", api->get_u32(context));
    printf("somefloat - %.2f\n", api->get_f64(context));
    printf("somestring - %s\n", api->get_string(context));
    return 0;
}

static const struct pm_import_desc randomizer_imports[] = {
    EXAMPLE_VALUES_IMPORT(&randomizer.values,
                          PM_DEP_REQUIRED | PM_DEP_INIT_BEFORE)
};

static const struct pm_lifecycle randomizer_lifecycle = {
    .init = randomizer_init
};

static const struct pm_module_desc randomizer_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "example.randomizer",
    .module_name = "Ручная случайная обработка значений",
    .default_enabled = true,
    .imports = randomizer_imports,
    .import_count = PM_ARRAY_COUNT(randomizer_imports),
    .lifecycle = &randomizer_lifecycle,
    .instance = &randomizer
};

PM_REGISTER_MODULE(randomizer_module);
