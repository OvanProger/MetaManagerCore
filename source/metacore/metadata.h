#ifndef METADATA_H
#define METADATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Тип значения определяет, как интерпретировать адрес опубликованной переменной. */
enum metadata_value_type {
    METADATA_VALUE_BOOL,
    METADATA_VALUE_I32,
    METADATA_VALUE_U32,
    METADATA_VALUE_F64,
    METADATA_VALUE_STRING
};

enum metadata_flags {
    METADATA_FLAG_READ_ONLY = 1u << 0,
    METADATA_FLAG_RECIPE    = 1u << 1
};

struct metadata_registry;
struct metadata_object;

/* Создаёт пустой реестр метаданных. */
struct metadata_registry *metadata_registry_create(void);

/* Освобождает реестр и все принадлежащие ему описания. */
void metadata_registry_destroy(struct metadata_registry *registry);

/* Реестр владеет созданным объектом и копиями всех строк метаданных. */
struct metadata_object *metadata_add_object(
    struct metadata_registry *registry,
    const char *category,
    const char *name,
    const char *owner_module);

/* Добавляет логическое поле в объект метаданных. */
int metadata_add_bool(
    struct metadata_object *object,
    const char *name,
    bool *value,
    const bool *active,
    unsigned flags);

/* Добавляет знаковое 32-битное поле с допустимым диапазоном. */
int metadata_add_i32(
    struct metadata_object *object,
    const char *name,
    int32_t *value,
    const bool *active,
    int32_t minimum,
    int32_t maximum,
    unsigned flags);

/* Добавляет беззнаковое 32-битное поле с допустимым диапазоном. */
int metadata_add_u32(
    struct metadata_object *object,
    const char *name,
    uint32_t *value,
    const bool *active,
    uint32_t minimum,
    uint32_t maximum,
    unsigned flags);

/* Добавляет вещественное поле с допустимым диапазоном. */
int metadata_add_f64(
    struct metadata_object *object,
    const char *name,
    double *value,
    const bool *active,
    double minimum,
    double maximum,
    unsigned flags);

/* Добавляет строковое поле с заданной вместимостью буфера. */
int metadata_add_string(
    struct metadata_object *object,
    const char *name,
    char *value,
    size_t capacity,
    const bool *active,
    unsigned flags);

/* Возвращает количество объектов в реестре. */
size_t metadata_registry_count(const struct metadata_registry *registry);

/* Печатает содержимое реестра в указанный поток. */
void metadata_dump(const struct metadata_registry *registry, FILE *stream);

#endif
