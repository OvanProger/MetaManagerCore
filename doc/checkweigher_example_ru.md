# Руководство: создаём модуль контрольных весов

[English](checkweigher_example_en.md) | **Русский**

Это руководство рассчитано на человека, который умеет читать простой код на
C, но только начинает знакомиться с MetaCore. Мы соберём модуль по частям и
разберём назначение каждой части.

К концу руководства модуль будет:

- хранить допустимый диапазон и измеренный вес;
- принимать дискретный сигнал запуска;
- принимать решение об отбраковке по положительному фронту сигнала;
- публиковать поля в необязательном реестре метаданных;
- предоставлять типизированный интерфейс другим модулям;
- автоматически обнаруживаться и связываться менеджером MetaCore.

Код контрольных весов в репозитории не поставляется. Имена файлов ниже — это
файлы, которые читатель создаёт в своём учебном приложении.

## 1. Определяем границы модуля

Контрольные весы отвечают только за алгоритм решения. Получение сигнала от АЦП,
управление конвейером и физическим отбраковщиком должны оставаться в других
модулях.

Входы алгоритма:

- `minimum_weight` и `maximum_weight` — допустимый диапазон;
- `measured_weight` — последнее измерение;
- `start_input` — команда обработать измерение.

Выход `reject_output` равен `true`, если продукт нужно отбросить. Решение
принимается только при переходе `start_input` из `false` в `true`. Такой переход
называется положительным фронтом. Пока нового фронта нет, выход сохраняется.

Благодаря этому модуль не зависит от частоты вызова фазы `RUN`.

## 2. Создаём публичный контракт

Создайте заголовочный файл `checkweigher.h`. Он описывает только то, что
разрешено знать потребителям; внутреннее состояние в заголовок не помещается.

```c
#ifndef CHECKWEIGHER_MODULE_H
#define CHECKWEIGHER_MODULE_H

#include "metacore/module_manager.h"

#include <stdbool.h>
#include <stddef.h>

#define CHECKWEIGHER_INTERFACE_ID "device.checkweigher"
#define CHECKWEIGHER_API_MAJOR 1u
#define CHECKWEIGHER_API_MINOR 0u
```

`CHECKWEIGHER_INTERFACE_ID` — строковое имя контракта. По нему MetaCore
сопоставляет поставщика и потребителя при запуске. `MAJOR` меняют при
несовместимом изменении контракта, а `MINOR` — при совместимом расширении.

Опишем таблицу операций:

```c
struct checkweigher_api_v1 {
    size_t struct_size;
    void (*set_start)(void *context, bool value);
    void (*set_weight)(void *context, double value);
    bool (*must_reject)(const void *context);
};
```

Это обычная структура C с указателями на функции. `context` позволяет одним
операциям работать с разными экземплярами состояния. `struct_size` помогает
безопасно расширять таблицу: при связывании можно проверить её размер.

Потребитель хранит типизированную ссылку:

```c
struct checkweigher_ref {
    const struct checkweigher_api_v1 *api;
    void *context;
};

int checkweigher_ref_bind(void *destination,
                          const struct pm_service_view *service);
```

До стадии `bind all` ссылка пуста. Во время связывания MetaCore передаст
найденный сервис в `checkweigher_ref_bind()`, а она проверит контракт и заполнит
ссылку.

## 3. Описываем импорт и экспорт

Следующие макросы превращают типизированный контракт в описатели MetaCore:

```c
#define CHECKWEIGHER_REF(pointer)                                      \
    _Generic((pointer), struct checkweigher_ref *: (pointer))

#define CHECKWEIGHER_IMPORT(pointer, instance, dependency_flags)       \
    {                                                                  \
        .interface_id = CHECKWEIGHER_INTERFACE_ID,                     \
        .required_major = CHECKWEIGHER_API_MAJOR,                      \
        .minimum_minor = CHECKWEIGHER_API_MINOR,                       \
        .provider_instance = (instance),                               \
        .flags = (dependency_flags),                                   \
        .destination = CHECKWEIGHER_REF(pointer),                      \
        .bind = checkweigher_ref_bind                                  \
    }

#define CHECKWEIGHER_EXPORT(api_pointer, context_pointer, instance)    \
    {                                                                  \
        .interface_id = CHECKWEIGHER_INTERFACE_ID,                     \
        .major = CHECKWEIGHER_API_MAJOR,                               \
        .minor = CHECKWEIGHER_API_MINOR,                               \
        .instance_name = (instance),                                   \
        .api = _Generic((api_pointer),                                 \
            const struct checkweigher_api_v1 *: (api_pointer)),        \
        .context = (context_pointer)                                   \
    }

#define CHECKWEIGHER_IMPORT_MAIN(pointer, dependency_flags)            \
    CHECKWEIGHER_IMPORT((pointer), PM_DEFAULT_INSTANCE_NAME,           \
                        (dependency_flags))

#define CHECKWEIGHER_EXPORT_MAIN(api_pointer, context_pointer)         \
    CHECKWEIGHER_EXPORT((api_pointer), (context_pointer),              \
                        PM_DEFAULT_INSTANCE_NAME)
```

Импорт сообщает менеджеру, какой контракт и экземпляр требуются, обязательна
ли зависимость, куда записать ссылку и какой функцией её проверить. Экспорт
сообщает, какую версию контракта предоставляет модуль, где находится таблица
операций и с каким состоянием её вызывать.

`_Generic` проверяет тип указателя во время компиляции. Стандартное имя
экземпляра `main` позволяет не повторять строку в каждом модуле.

Добавим удобные обёртки:

```c
/* Сообщает, был ли интерфейс успешно связан. */
static inline bool checkweigher_is_bound(const struct checkweigher_ref *ref)
{
    return ref != NULL && ref->api != NULL;
}



/* Передаёт состояние входа запуска связанному экземпляру. */
static inline void checkweigher_set_start(
    const struct checkweigher_ref *ref, bool value)
{
    ref->api->set_start(ref->context, value);
}



/* Передаёт измеренный вес связанному экземпляру. */
static inline void checkweigher_set_weight(
    const struct checkweigher_ref *ref, double value)
{
    ref->api->set_weight(ref->context, value);
}



/* Возвращает последнее решение об отбраковке. */
static inline bool checkweigher_must_reject(
    const struct checkweigher_ref *ref)
{
    return ref->api->must_reject(ref->context);
}

#endif
```

Обёртки скрывают ручную передачу `context`. Вызывать их можно только после
успешного `bind all`.

## 4. Создаём закрытое состояние

В файле реализации `checkweigher.c` подключим собственный контракт и контракт
реестра метаданных:

```c
#include "modules/checkweigher/checkweigher.h"
#include "modules/metadata_core/metadata_core.h"

#include <string.h>

struct checkweigher_state {
    struct metadata_registry_ref metadata;
    double minimum_weight;
    double maximum_weight;
    double measured_weight;
    bool start_input;
    bool previous_start_input;
    bool reject_output;
};

static struct checkweigher_state checkweigher = {
    .minimum_weight = 90.0,
    .maximum_weight = 110.0,
    .measured_weight = 100.0
};
```

Состояние не видно потребителям, поэтому его представление можно менять без
изменения контракта. `previous_start_input` нужен для обнаружения фронта. Поле
`metadata` заполнит менеджер, если найдёт реестр. Статическое время жизни важно:
реестр метаданных будет хранить указатели на опубликованные поля.

## 5. Реализуем операции API

```c
/* Сохраняет новое состояние входа запуска. */
static void api_set_start(void *context, bool value)
{
    ((struct checkweigher_state *)context)->start_input = value;
}



/* Сохраняет новое измерение веса. */
static void api_set_weight(void *context, double value)
{
    ((struct checkweigher_state *)context)->measured_weight = value;
}



/* Возвращает последнее принятое решение. */
static bool api_must_reject(const void *context)
{
    return ((const struct checkweigher_state *)context)->reject_output;
}

static const struct checkweigher_api_v1 checkweigher_api = {
    .struct_size = sizeof(checkweigher_api),
    .set_start = api_set_start,
    .set_weight = api_set_weight,
    .must_reject = api_must_reject
};
```

Таблица `checkweigher_api` содержит операции, но не состояние. Конкретное
состояние будет передано отдельно в поле `context` экспорта.

## 6. Проверяем сервис при связывании

```c
/* Проверяет универсальный сервис и заполняет типизированную ссылку. */
int checkweigher_ref_bind(void *destination,
                          const struct pm_service_view *service)
{
    struct checkweigher_ref *ref = destination;
    const struct checkweigher_api_v1 *api;

    if (ref == NULL || service == NULL || service->api == NULL ||
        strcmp(service->interface_id, CHECKWEIGHER_INTERFACE_ID) != 0 ||
        service->major != CHECKWEIGHER_API_MAJOR)
        return -1;

    api = service->api;
    if (api->struct_size < sizeof(*api))
        return -1;

    ref->api = api;
    ref->context = service->context;
    return 0;
}
```

Повторная проверка на границе типизированного API защищает от ошибочного
описателя. Ненулевой результат останавливает `bind all`, поэтому рабочая логика
не запускается с неправильным интерфейсом.

## 7. Публикуем необязательные метаданные

Алгоритм должен работать без HMI и консоли, поэтому реестр будет необязательной
зависимостью:

```c
/* Публикует параметры весов в связанном реестре. */
static int publish_metadata(struct checkweigher_state *self)
{
    struct metadata_object *object;

    object = self->metadata.api->add_object(
        self->metadata.context, "Устройства", "Контрольные весы",
        "device.checkweigher");
    if (object == NULL)
        return -1;

    if (self->metadata.api->add_f64(
            self->metadata.context, object, "minimum_weight",
            &self->minimum_weight, NULL, 0.0, 100000.0,
            METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_f64(
            self->metadata.context, object, "maximum_weight",
            &self->maximum_weight, NULL, 0.0, 100000.0,
            METADATA_FLAG_RECIPE) != 0)
        return -1;
    if (self->metadata.api->add_f64(
            self->metadata.context, object, "measured_weight",
            &self->measured_weight, NULL, 0.0, 100000.0,
            METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    if (self->metadata.api->add_bool(
            self->metadata.context, object, "start_input",
            &self->start_input, NULL, METADATA_FLAG_READ_ONLY) != 0)
        return -1;
    return self->metadata.api->add_bool(
        self->metadata.context, object, "reject_output",
        &self->reject_output, NULL, METADATA_FLAG_READ_ONLY);
}



/* Публикует метаданные, только если необязательный реестр найден. */
static int checkweigher_init(void *instance)
{
    struct checkweigher_state *self = instance;

    if (!metadata_registry_ref_is_bound(&self->metadata))
        return 0;
    return publish_metadata(self);
}
```

`METADATA_FLAG_RECIPE` отмечает настраиваемые уставки. Измерение, вход и выход
имеют `METADATA_FLAG_READ_ONLY`: представление может их показать, но не менять.

## 8. Реализуем фазу RUN

```c
/* Принимает решение по положительному фронту входа во время RUN. */
static int checkweigher_step(void *instance, enum pm_phase phase)
{
    struct checkweigher_state *self = instance;
    bool rising_edge;

    if (phase != PM_PHASE_RUN)
        return 0;

    rising_edge = self->start_input && !self->previous_start_input;
    self->previous_start_input = self->start_input;
    if (!rising_edge)
        return 0;

    self->reject_output =
        self->minimum_weight > self->maximum_weight ||
        self->measured_weight < self->minimum_weight ||
        self->measured_weight > self->maximum_weight;
    return 0;
}
```

Текущее состояние входа сохраняется в каждом `RUN`, даже если фронта нет.
Ошибочная настройка `minimum > maximum` приводит к безопасной отбраковке.
Ненулевой результат функции означал бы ошибку жизненного цикла.

## 9. Объявляем экспорт, импорт и жизненный цикл

```c
static const struct pm_export_desc checkweigher_exports[] = {
    CHECKWEIGHER_EXPORT_MAIN(&checkweigher_api, &checkweigher)
};

static const struct pm_import_desc checkweigher_imports[] = {
    METADATA_REGISTRY_IMPORT_MAIN(
        &checkweigher.metadata,
        PM_DEP_OPTIONAL | PM_DEP_INIT_BEFORE)
};

static const struct pm_lifecycle checkweigher_lifecycle = {
    .init = checkweigher_init,
    .step = checkweigher_step
};
```

Экспорт соединяет контракт, операции и состояние. `PM_DEP_OPTIONAL` разрешает
работу без реестра, а `PM_DEP_INIT_BEFORE` требует инициализировать найденный
реестр раньше весов. Обработчики `start`, `stop` и `deinit` не указаны, потому
что этому простому алгоритму они не нужны.

## 10. Регистрируем модуль

```c
static const struct pm_module_desc checkweigher_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "device.checkweigher",
    .module_name = "Контрольные весы",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_RUN),
    .exports = checkweigher_exports,
    .export_count = PM_ARRAY_COUNT(checkweigher_exports),
    .imports = checkweigher_imports,
    .import_count = PM_ARRAY_COUNT(checkweigher_imports),
    .lifecycle = &checkweigher_lifecycle,
    .instance = &checkweigher
};

PM_REGISTER_MODULE(checkweigher_module);
```

`module_id` — уникальное техническое имя, `module_name` — имя для человека,
`phase_mask` добавляет модуль в план `RUN`, а `instance` передаётся функциям
жизненного цикла. `magic` и `descriptor_abi` защищают от несовместимых
описателей.

`PM_REGISTER_MODULE` помещает указатель в linker section `pm_modules`. Поэтому
`main()` не содержит ручного списка модулей. Но файл реализации всё равно
должен участвовать в компоновке приложения.

## 11. Используем API из другого модуля

Потребитель хранит типизированную ссылку и объявляет обязательный импорт:

```c
#include "checkweigher.h"

struct transport_state {
    struct checkweigher_ref checkweigher;
};

static struct transport_state transport;

static const struct pm_import_desc transport_imports[] = {
    CHECKWEIGHER_IMPORT_MAIN(
        &transport.checkweigher,
        PM_DEP_REQUIRED | PM_DEP_START_BEFORE)
};
```

Если поставщика нет, `resolve` завершится до `init` и `RUN`.
`PM_DEP_START_BEFORE` требует запустить поставщика раньше потребителя.

Передача измерения:

```c
checkweigher_set_start(&transport.checkweigher, false);
/* Между снятием и установкой входа должен пройти хотя бы один RUN. */
checkweigher_set_weight(&transport.checkweigher, 125.0);
checkweigher_set_start(&transport.checkweigher, true);
```

После следующего выполнения весов результат доступен через:

```c
bool reject = checkweigher_must_reject(&transport.checkweigher);
```

Если потребитель тоже работает в `RUN`, задайте порядок этой фазы явно:

```c
static const struct pm_order_desc transport_order[] = {
    { .phase = PM_PHASE_RUN, .after_module_id = "device.checkweigher" }
};
```

Теперь в `RUN` сначала вычисляется решение, затем транспорт читает его и
готовит входы для следующего цикла.

Массивы сами по себе ещё не используются. Их нужно указать в описателе
транспортного модуля:

```c
static const struct pm_module_desc transport_module = {
    .magic = PM_DESCRIPTOR_MAGIC,
    .descriptor_abi = PM_DESCRIPTOR_ABI,
    .module_id = "device.transport",
    .module_name = "Транспорт",
    .default_enabled = true,
    .phase_mask = PM_PHASE_BIT(PM_PHASE_RUN),
    .imports = transport_imports,
    .import_count = PM_ARRAY_COUNT(transport_imports),
    .ordering = transport_order,
    .ordering_count = PM_ARRAY_COUNT(transport_order),
    .lifecycle = &transport_lifecycle,
    .instance = &transport
};

PM_REGISTER_MODULE(transport_module);
```

`transport_lifecycle` здесь обозначает таблицу обработчиков транспорта,
которую потребитель реализует для своей задачи. Главное в этом фрагменте —
поля `imports` и `ordering`: без них менеджер не увидит объявленные массивы.

## 12. Включаем учебный модуль в приложение

MetaCore связывает интерфейсы при запуске, но не компилирует исходники сам.
После создания файлов добавьте их в собственную цель:

```cmake
add_executable(checkweigher_tutorial
    source/tutorial_main.c
    source/metacore/metadata.c
    source/metacore/interfaces.c
    source/metacore/module_manager.c
    source/modules/metadata_core/metadata_core.c
    source/modules/checkweigher/checkweigher.c
    source/modules/transport/transport.c)

target_include_directories(checkweigher_tutorial PRIVATE source)
```

Этой учебной цели нет в штатной сборке MetaCore. Она заработает после того, как
вы создадите перечисленные учебные файлы. Если объектный файл модуля не попадёт
в компоновку, его регистрационная запись тоже не попадёт в программу.

Точка входа выполняет общий жизненный цикл:

```text
discover -> resolve -> build plans -> bind all
         -> init all -> start all -> RUN
         -> destroy
```

Для нескольких продуктов `RUN` вызывается многократно. `pm_manager_destroy()`
сам останавливает и деинициализирует запущенные модули в обратном порядке.

## 13. Проверяем результат

Проверьте три последовательности:

1. Вес `100.0` и новый фронт дают `reject_output == false`.
2. После снятия входа и одного `RUN` вес `125.0` с новым фронтом даёт `true`.
3. При `minimum_weight > maximum_weight` следующий продукт отбраковывается.

Для изучения планов включите подробный журнал:

```c
pm_manager_set_log(manager, stderr, PM_LOG_DEBUG);
```

В нём должны быть видны модуль `device.checkweigher`, экспорт версии `1.0`,
связанный импорт потребителя и рассчитанный порядок `RUN`.

## Частые ошибки

### Модуль не обнаружен

Проверьте участие файла реализации в цели и наличие `PM_REGISTER_MODULE`. Для
статической библиотеки линкеру может потребоваться `--whole-archive`.

### `resolve` не находит интерфейс

Сравните `interface_id`, `MAJOR`-версию и имя экземпляра в импорте и экспорте.
Строки сравниваются буквально.

### `bind all` завершается ошибкой

Проверьте `struct_size`, тип таблицы API и функцию связывания.

### Решение не меняется

Изменение веса само по себе не создаёт команду обработки. Снимите вход,
выполните `RUN`, затем снова установите его.

### Программа падает при вызове API

Нельзя вызывать обёртки до успешного `bind all`. Для необязательного импорта
сначала проверяйте `checkweigher_is_bound()`.

## Что важно понять

Обычный `#include` только сделал типы видимыми компилятору. Он не выбрал
поставщика и не заполнил `struct checkweigher_ref`.

MetaCore при запуске:

1. находит зарегистрированные описатели;
2. сопоставляет импорт с экспортом по контракту, версии и экземпляру;
3. строит безопасный порядок жизненного цикла и фаз;
4. передаёт потребителю таблицу операций и контекст поставщика.

В этом состоит разрешение зависимостей и связывание интерфейсов при запуске для
статически скомпонованных C-модулей.
