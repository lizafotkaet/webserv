NAME := webserv

CXX := c++
# TODO: add the Werror flag back, remove g and fsanitize
CXXFLAGS := -Wall -Wextra -std=c++2b -g -fsanitize=address,undefined

INC_DIR := include
SRC_DIR := src
BUILD_DIR := build

#MIKA I CHANGE MAKEFILE A BITTT

SRCS := \
	$(SRC_DIR)/main.cpp \
	$(SRC_DIR)/cgi/Cgi.cpp \
	$(SRC_DIR)/client/Client_stuff.cpp \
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

HEADERS := \
	$(INC_DIR)/includes.h \
	$(INC_DIR)/cgi/Cgi.hpp \
	$(INC_DIR)/cgi/CgiResponseType.hpp \
	$(INC_DIR)/config/ConfigDirectiveLevel.hpp \
	$(INC_DIR)/config/ConfigDirectiveType.hpp \
	$(INC_DIR)/config/ConfigHelpers.hpp \
	$(INC_DIR)/config/ListenAddress.hpp \
	$(INC_DIR)/config/LocationConfig.hpp \
	$(INC_DIR)/config/ServerConfig.hpp \
	$(INC_DIR)/config/WebservConfig.hpp \
	$(INC_DIR)/helpers/GeneralHelpers.hpp \
	$(INC_DIR)/helpers/MultipartHelpers.hpp \
	$(INC_DIR)/helpers/WSConvert.hpp \
	$(INC_DIR)/helpers/WSNumbers.hpp \
	$(INC_DIR)/http/HttpMethod.hpp \
	$(INC_DIR)/http/HttpParser.hpp \
	$(INC_DIR)/http/HttpParserBodyType.hpp \
	$(INC_DIR)/http/HttpParserResultState.hpp \
	$(INC_DIR)/http/HttpParserState.hpp \
	$(INC_DIR)/http/HttpRequest.hpp \
	$(INC_DIR)/http/HttpResponse.hpp \
	$(INC_DIR)/http/HttpResponseBuilder.hpp \
	$(INC_DIR)/http/HttpStatusCode.hpp \
	$(INC_DIR)/http/Router.h \
	$(INC_DIR)/server/Client.h \
	$(INC_DIR)/server/constants.h \
	$(INC_DIR)/server/Server.h

OBJS := $(SRCS:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(INC_DIR) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re

# Woo Claude generated Makefile because I will never learn how these work
