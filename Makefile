NAME := webserv

CXX := c++
# TODO: add the Werror flag back, remove g and fsanitize
CXXFLAGS := -Wall -Wextra -std=c++23 -g -fsanitize=address,undefined

INC_DIR := include
SRC_DIR := src
BUILD_DIR := build

SRCS := $(shell find $(SRC_DIR) -name '*.cpp')
OBJS := $(SRCS:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)
DEPS := $(OBJS:.o=.d)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) -MMD -MP -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re

-include $(DEPS)

# Woo Claude generated Makefile because I will never learn how these work
# TODO: Towards the end of the project, specify all the files one by one rather than relying on just taking everything in the folder