MODE ?= debug
BUILD_DIR = build/$(MODE)
CFLAGS += -Wall -Werror -Wextra -I include

ifeq ($(MODE),debug)
CFLAGS += --coverage
LDFLAGS += --coverage
else
CFLAGS += -Os
LDFLAGS += -s
endif

LIB = $(BUILD_DIR)/libamoeba.a
OBJ = $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(wildcard src/*.c))
UNIT_TEST = $(BUILD_DIR)/unit_test
UNIT_TEST_OBJ = $(patsubst test/unit/%.c,$(BUILD_DIR)/%.o,$(wildcard test/unit/*.c))
UNIT_TEST_LOG = $(BUILD_DIR)/unit_test.log
UNIT_TEST_COV_INFO = $(BUILD_DIR)/unit_test.coverage
UNIT_TEST_COV_HTML = $(BUILD_DIR)/unit_test_coverage_html/index.html

all: $(LIB) test

$(LIB): $(OBJ)
	ar rcs $(@) $(^)

$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(COMPILE.c) $(OUTPUT_OPTION) $(^)

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(UNIT_TEST): $(LIB)
$(UNIT_TEST): $(UNIT_TEST_OBJ)
	$(LINK.o) $(^) $(LOADLIBES) $(LDLIBS) -L $(BUILD_DIR) -lamoeba -o $(@)

$(BUILD_DIR)/%.o: test/unit/%.c | $(BUILD_DIR)
	$(COMPILE.c) -I test/unit $(OUTPUT_OPTION) $(^)

$(UNIT_TEST_LOG): $(UNIT_TEST)
	./test/unit/run.sh $(^) $(@)

$(UNIT_TEST_COV_INFO): $(UNIT_TEST_LOG)
	lcov -c -d . -o $(@).all 2>&1
	lcov -e $(@).all -o $(@) "*/src/*" 2>&1

$(UNIT_TEST_COV_HTML): $(UNIT_TEST_COV_INFO)
	genhtml -o $(dir $(@)) $(^) 2>&1

test: $(UNIT_TEST_COV_HTML)

clean:
	rm -rf $(BUILD_DIR)
