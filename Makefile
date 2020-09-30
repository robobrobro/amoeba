MODE ?= debug
BUILD_DIR = build/$(MODE)
CFLAGS += -Wall -Werror -Wextra -I include

ifeq ($(MODE),debug)
CFLAGS += -g
else
CFLAGS += -Os
LDFLAGS += -s
endif

LIB = $(BUILD_DIR)/libamoeba.a
OBJ = $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(wildcard src/*.c))
UNIT_TEST = $(BUILD_DIR)/unit_test
UNIT_TEST_OBJ = $(patsubst test/unit/%.c,$(BUILD_DIR)/%.o,$(wildcard test/unit/*.c))
UNIT_TEST_LOG = $(BUILD_DIR)/unit_test.log

all: $(LIB) test

$(LIB): $(OBJ) | $(BUILD_DIR)
	ar rcs $(@) $(^)

$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(COMPILE.c) $(OUTPUT_OPTION) $(^)

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(UNIT_TEST): $(LIB)
$(UNIT_TEST): $(UNIT_TEST_OBJ) | $(BUILD_DIR)
	$(LINK.o) $(^) $(LOADLIBES) $(LDLIBS) -L $(BUILD_DIR) -lamoeba -o $(@)

$(BUILD_DIR)/%.o: test/unit/%.c | $(BUILD_DIR)
	$(COMPILE.c) -I test/unit $(OUTPUT_OPTION) $(^)

$(UNIT_TEST_LOG): $(UNIT_TEST)
	@$(^) | tee $(@)

test: $(UNIT_TEST_LOG)

clean:
	rm -rf $(BUILD_DIR)
