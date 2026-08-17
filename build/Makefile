CC := gcc

EXAMPLE_1_TARGET := bin/example_1.exe
EXAMPLE_2_TARGET := bin/example_2.exe
OBJ_DIR := obj/make

CPPFLAGS := -Isource
CFLAGS := -std=gnu11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow
LDFLAGS :=
LDLIBS :=

CORE_SOURCES := \
	source/metacore/metadata.c \
	source/metacore/interfaces.c \
	source/metacore/module_manager.c

EXAMPLE_1_SOURCES := \
	source/example_1_main.c \
	$(CORE_SOURCES) \
	source/modules/metadata_core/metadata_core.c \
	source/modules/counter/counter.c \
	source/modules/monitor/monitor.c \
	source/modules/console/console.c \
	source/modules/cycle/cycle.c

EXAMPLE_2_SOURCES := \
	source/example_2_main.c \
	$(CORE_SOURCES) \
	source/modules/metadata_core/metadata_core.c \
	source/modules/example_values/example_values.c \
	source/modules/example_randomizer/example_randomizer.c

EXAMPLE_1_OBJECTS := $(EXAMPLE_1_SOURCES:%.c=$(OBJ_DIR)/%.o)
EXAMPLE_2_OBJECTS := $(EXAMPLE_2_SOURCES:%.c=$(OBJ_DIR)/%.o)
DEPFILES := $(sort $(EXAMPLE_1_OBJECTS:.o=.d) $(EXAMPLE_2_OBJECTS:.o=.d))

.PHONY: all example_1 example_2 clean rebuild

all: example_1 example_2
example_1: $(EXAMPLE_1_TARGET)
example_2: $(EXAMPLE_2_TARGET)

$(EXAMPLE_1_TARGET): $(EXAMPLE_1_OBJECTS) | bin
	$(CC) $(LDFLAGS) -o $@ $(EXAMPLE_1_OBJECTS) $(LDLIBS)

$(EXAMPLE_2_TARGET): $(EXAMPLE_2_OBJECTS) | bin
	$(CC) $(LDFLAGS) -o $@ $(EXAMPLE_2_OBJECTS) $(LDLIBS)

$(OBJ_DIR)/%.o: %.c
	@cmd /C if not exist "$(subst /,\,$(@D))" mkdir "$(subst /,\,$(@D))"
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

bin:
	@cmd /C if not exist "bin" mkdir "bin"

clean:
	@cmd /C if exist "obj\make" rmdir /S /Q "obj\make"
	@cmd /C if exist "bin\example_1.exe" del /Q "bin\example_1.exe"
	@cmd /C if exist "bin\example_2.exe" del /Q "bin\example_2.exe"

rebuild: clean all

-include $(DEPFILES)
