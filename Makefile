CC = gcc
CFLAGS = -Wall -Wextra -Werror -g

SRC = utils.c
TEST_SRC = tests/test_utils.c
OBJ_DIR = obj
OBJ = $(OBJ_DIR)/utils.o
TEST_OBJ = $(OBJ_DIR)/test_utils.o
TEST_EXEC = $(TEST_SRC:.c=)  # Keeps the same name as the source file

SRCS = $(wildcard *.c)
OBJ_FILES = $(patsubst %.c,$(OBJ_DIR)/%.o,$(SRCS))

MAIN_SRC = main.c dhcp.c hash.c globals.c queue.c management_app.c
MAIN_EXEC = main

# all: $(TEST_EXEC) $(MAIN_EXEC)

all: $(OBJ_FILES)
	$(CC) $(CFLAGS) -o router $^ -lpthread

# Ensure obj directory exists
# $(OBJ_DIR):
# 	mkdir -p $(OBJ_DIR)

# # Compile utils.c into obj/utils.o
# $(OBJ): $(SRC) | $(OBJ_DIR)
# 	$(CC) $(CFLAGS) -c $< -o $@

# # Compile test_utils.c into obj/test_utils.o
# $(TEST_OBJ): $(TEST_SRC) | $(OBJ_DIR)
# 	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/%.o: %.c
	@mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@


# Link the test executable with the same name as the source file
# $(TEST_EXEC): $(TEST_OBJ) $(OBJ)
# 	$(CC) $(CFLAGS) -o $@ $^

# # Compile main executable
# $(MAIN_EXEC): $(MAIN_SRC)
# 	$(CC) -o $@ $^

# nat:
# 	$(CC) $(CFLAGS) -c nat.o

clean:
	rm -rf $(OBJ_DIR) $(TEST_EXEC) $(MAIN_EXEC)
	rm router

.PHONY: all clean
