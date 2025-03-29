CC = gcc
CFLAGS = -Wall -Wextra -g
SRC_DIR = .
TEST_DIR = tests
OBJDIR = .
SRC = $(SRC_DIR)/utils.c $(TEST_DIR)/test_utils.c
OBJ = $(SRC:%.c=$(OBJDIR)/%.o)
TARGET = test_utils

# Build the target (test_utils executable)
$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $(TARGET)

# Build object files
$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Clean up object files and the target
clean:
	rm -rf $(OBJDIR) $(TARGET)

# Run the test
run: $(TARGET)
	./$(TARGET)

.PHONY: clean run
