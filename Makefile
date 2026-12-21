NAME := webserv

CXX := c++
# TODO: add the Werror flag back, remove g and fsanitize
# -fsanitize=address,undefined -g
CXXFLAGS := -Wall -Wextra -Werror -std=c++2b
DEPFLAGS := -MMD -MP

INC_DIR := include
SRC_DIR := src
BUILD_DIR := build

#MIKA I CHANGE MAKEFILE A BITTT

SRCS := \
	$(SRC_DIR)/main.cpp \
	$(SRC_DIR)/cgi/Cgi.cpp \
	$(SRC_DIR)/client/Client_stuff.cpp \
	$(SRC_DIR)/client/Client_cgi.cpp \
	$(SRC_DIR)/config/WebservConfig.cpp \
	$(SRC_DIR)/helpers/ConfigHelpers.cpp \
	$(SRC_DIR)/helpers/GeneralHelpers.cpp \
	$(SRC_DIR)/helpers/MultipartHelpers.cpp \
	$(SRC_DIR)/helpers/WSNumbers.cpp \
	$(SRC_DIR)/http/HttpParser.cpp \
	$(SRC_DIR)/http/HttpResponse.cpp \
	$(SRC_DIR)/http/HttpResponseBuilder.cpp \
	$(SRC_DIR)/http/Router.cpp \
	$(SRC_DIR)/http/Router_decode.cpp \
	$(SRC_DIR)/http/Router_helpers.cpp \
	$(SRC_DIR)/server/cgi_handlers.cpp \
	$(SRC_DIR)/server/epoll_wrappers.cpp \
	$(SRC_DIR)/server/event_loop.cpp \
	$(SRC_DIR)/server/set_connection.cpp \
	$(SRC_DIR)/server/timeouts.cpp


OBJS := $(SRCS:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)
DEPS := $(OBJS:.o=.d)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -I$(INC_DIR) -c $< -o $@

-include $(DEPS)

clean:
	rm -rf $(BUILD_DIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re

# Woo Claude generated Makefile because I will never learn how these work
