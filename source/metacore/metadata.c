#include "metadata.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

union metadata_limits {
    struct { int32_t minimum, maximum; } i32;
    struct { uint32_t minimum, maximum; } u32;
    struct { double minimum, maximum; } f64;
    size_t string_capacity;
};

struct metadata_field {
    char *name;
    enum metadata_value_type type;
    void *value;
    const bool *active;
    unsigned flags;
    union metadata_limits limits;
};

struct metadata_object {
    char *category;
    char *name;
    char *owner_module;
    struct metadata_field *fields;
    size_t field_count;
    size_t field_capacity;
};

struct metadata_registry {
    struct metadata_object **objects;
    size_t object_count;
    size_t object_capacity;
};



// Копирует исходную строку в новый выделенный буфер, чтобы метаданные не зависели от внешней памяти.
/* Создаёт принадлежащую реестру копию строки. */
static char *metadata_copy_string(const char *source)
{
    size_t length;
    char *copy;

    if (source == NULL)
        return NULL;
    length = strlen(source) + 1u;
    copy = malloc(length);
    if (copy != NULL)
        memcpy(copy, source, length);
    return copy;
}



// Увеличивает вместимость массива объектов при необходимости и сохраняет текущий реестр в рабочем состоянии.
/* Увеличивает массив объектов метаданных при нехватке места. */
static int metadata_reserve_objects(struct metadata_registry *registry)
{
    size_t capacity;
    void *memory;

    if (registry->object_count < registry->object_capacity)
        return 0;
    capacity = registry->object_capacity == 0u ? 8u : registry->object_capacity * 2u;
    memory = realloc(registry->objects, capacity * sizeof(*registry->objects));
    if (memory == NULL)
        return -1;
    registry->objects = memory;
    registry->object_capacity = capacity;
    return 0;
}



// Добавляет поле в текущий объект метаданных и сохраняет тип, значение и ограничения.
/* Добавляет в объект общее описание поля и возвращает созданную запись. */
static struct metadata_field *metadata_append_field(
    struct metadata_object *object,
    const char *name,
    enum metadata_value_type type,
    void *value,
    const bool *active,
    unsigned flags)
{
    size_t capacity;
    void *memory;
    struct metadata_field *field;

    if (object == NULL || name == NULL || value == NULL)
        return NULL;
    if (object->field_count == object->field_capacity) {
        capacity = object->field_capacity == 0u ? 8u : object->field_capacity * 2u;
        memory = realloc(object->fields, capacity * sizeof(*object->fields));
        if (memory == NULL)
            return NULL;
        object->fields = memory;
        object->field_capacity = capacity;
    }
    field = &object->fields[object->field_count];
    memset(field, 0, sizeof(*field));
    field->name = metadata_copy_string(name);
    if (field->name == NULL)
        return NULL;
    field->type = type;
    field->value = value;
    field->active = active;
    field->flags = flags;
    object->field_count++;
    return field;
}



// Создаёт новый контейнер для всех объектов метаданных и их описаний.
/* Создаёт пустой реестр метаданных. */
struct metadata_registry *metadata_registry_create(void)
{
    return calloc(1u, sizeof(struct metadata_registry));
}



// Освобождает память всех объектов, полей и строк, хранящихся в реестре.
/* Освобождает реестр вместе со всеми объектами, полями и строками. */
void metadata_registry_destroy(struct metadata_registry *registry)
{
    size_t object_index;

    if (registry == NULL)
        return;
    for (object_index = 0u; object_index < registry->object_count; ++object_index) {
        struct metadata_object *object = registry->objects[object_index];
        size_t field_index;
        for (field_index = 0u; field_index < object->field_count; ++field_index)
            free(object->fields[field_index].name);
        free(object->fields);
        free(object->category);
        free(object->name);
        free(object->owner_module);
        free(object);
    }
    free(registry->objects);
    free(registry);
}



// Добавляет новый объект метаданных с категорией, именем и владельцем в реестр.
/* Создаёт объект метаданных с категорией, именем и владельцем. */
struct metadata_object *metadata_add_object(
    struct metadata_registry *registry,
    const char *category,
    const char *name,
    const char *owner_module)
{
    struct metadata_object *object;

    if (registry == NULL || category == NULL || name == NULL || owner_module == NULL)
        return NULL;
    if (metadata_reserve_objects(registry) != 0)
        return NULL;
    object = calloc(1u, sizeof(*object));
    if (object == NULL)
        return NULL;
    object->category = metadata_copy_string(category);
    object->name = metadata_copy_string(name);
    object->owner_module = metadata_copy_string(owner_module);
    if (object->category == NULL || object->name == NULL || object->owner_module == NULL) {
        free(object->category);
        free(object->name);
        free(object->owner_module);
        free(object);
        return NULL;
    }
    registry->objects[registry->object_count++] = object;
    return object;
}



// Добавляет булево поле в объект и фиксирует его активность и флаги метаданных.
/* Публикует в объекте логическое значение. */
int metadata_add_bool(struct metadata_object *object, const char *name, bool *value,
                      const bool *active, unsigned flags)
{
    return metadata_append_field(object, name, METADATA_VALUE_BOOL, value, active, flags) == NULL ? -1 : 0;
}



// Добавляет целочисленное поле со значением и ограничениями диапазона.
/* Публикует знаковое 32-битное значение и его допустимый диапазон. */
int metadata_add_i32(struct metadata_object *object, const char *name, int32_t *value,
                     const bool *active, int32_t minimum, int32_t maximum, unsigned flags)
{
    struct metadata_field *field = metadata_append_field(object, name, METADATA_VALUE_I32, value, active, flags);
    if (field == NULL)
        return -1;
    field->limits.i32.minimum = minimum;
    field->limits.i32.maximum = maximum;
    return 0;
}



// Добавляет беззнаковое целочисленное поле со значением и ограничениями диапазона.
/* Публикует беззнаковое 32-битное значение и его допустимый диапазон. */
int metadata_add_u32(struct metadata_object *object, const char *name, uint32_t *value,
                     const bool *active, uint32_t minimum, uint32_t maximum, unsigned flags)
{
    struct metadata_field *field = metadata_append_field(object, name, METADATA_VALUE_U32, value, active, flags);
    if (field == NULL)
        return -1;
    field->limits.u32.minimum = minimum;
    field->limits.u32.maximum = maximum;
    return 0;
}



// Добавляет поле типа double с ограничением диапазона для числового значения.
/* Публикует значение double и его допустимый диапазон. */
int metadata_add_f64(struct metadata_object *object, const char *name, double *value,
                     const bool *active, double minimum, double maximum, unsigned flags)
{
    struct metadata_field *field = metadata_append_field(object, name, METADATA_VALUE_F64, value, active, flags);
    if (field == NULL)
        return -1;
    field->limits.f64.minimum = minimum;
    field->limits.f64.maximum = maximum;
    return 0;
}



// Добавляет текстовое поле и сохраняет ёмкость буфера для сериализации и вывода.
/* Публикует строковый буфер и сохраняет его вместимость. */
int metadata_add_string(struct metadata_object *object, const char *name, char *value,
                        size_t capacity, const bool *active, unsigned flags)
{
    struct metadata_field *field = metadata_append_field(object, name, METADATA_VALUE_STRING, value, active, flags);
    if (field == NULL)
        return -1;
    field->limits.string_capacity = capacity;
    return 0;
}



// Возвращает число объектов в реестре или ноль, если реестр не существует.
/* Возвращает количество объектов в реестре. */
size_t metadata_registry_count(const struct metadata_registry *registry)
{
    return registry == NULL ? 0u : registry->object_count;
}



// Печатает одно поле объекта с типом, значением, диапазоном и состоянием активности.
/* Печатает имя, тип, значение и атрибуты одного поля. */
static void print_field(const struct metadata_field *field, FILE *stream)
{
    bool active = field->active == NULL || *field->active;
    fprintf(stream, "      - %-20s type=", field->name);
    switch (field->type) {
    case METADATA_VALUE_BOOL:
        fprintf(stream, "BOOL   value=%s", *(const bool *)field->value ? "true" : "false");
        break;
    case METADATA_VALUE_I32:
        fprintf(stream, "I32    value=%" PRId32 " range=[%" PRId32 ", %" PRId32 "]",
                *(const int32_t *)field->value, field->limits.i32.minimum, field->limits.i32.maximum);
        break;
    case METADATA_VALUE_U32:
        fprintf(stream, "U32    value=%" PRIu32 " range=[%" PRIu32 ", %" PRIu32 "]",
                *(const uint32_t *)field->value, field->limits.u32.minimum, field->limits.u32.maximum);
        break;
    case METADATA_VALUE_F64:
        fprintf(stream, "F64    value=%.3f range=[%.3f, %.3f]",
                *(const double *)field->value, field->limits.f64.minimum, field->limits.f64.maximum);
        break;
    case METADATA_VALUE_STRING:
        fprintf(stream, "STRING value=\"%s\" capacity=%zu",
                (const char *)field->value, field->limits.string_capacity);
        break;
    }
    fprintf(stream, " active=%s", active ? "yes" : "no");
    if ((field->flags & METADATA_FLAG_READ_ONLY) != 0u)
        fputs(" read-only", stream);
    if ((field->flags & METADATA_FLAG_RECIPE) != 0u)
        fputs(" recipe", stream);
    fputc('\n', stream);
}



// Выводит весь реестр метаданных в человекочитаемом виде для диагностики и сериализации.
/* Печатает полное содержимое реестра в удобном для чтения виде. */
void metadata_dump(const struct metadata_registry *registry, FILE *stream)
{
    size_t object_index;

    if (registry == NULL || stream == NULL)
        return;
    fprintf(stream, "\nMetadata: objects=%zu\n", registry->object_count);
    for (object_index = 0u; object_index < registry->object_count; ++object_index) {
        const struct metadata_object *object = registry->objects[object_index];
        size_t field_index;
        fprintf(stream, "  [%s] %s (owner=%s, fields=%zu)\n",
                object->category, object->name, object->owner_module, object->field_count);
        for (field_index = 0u; field_index < object->field_count; ++field_index)
            print_field(&object->fields[field_index], stream);
    }
}
