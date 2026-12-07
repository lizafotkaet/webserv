NAME = webserv

CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++23

SRCDIR = src
OBJDIR = obj

# Include paths: all header folders + enum folder.
# include/server is added because some files do #include "Server.h" directly.
INCLUDES = -Iinclude -Iinclude/server -Ienum

SRCS =	$(SRCDIR)/main.cpp \
		$(SRCDIR)/client/Client_stuff.cpp \
		$(SRCDIR)/http/HttpParser.cpp \
		$(SRCDIR)/server/event_loop.cpp \
		$(SRCDIR)/server/set_connection.cpp \
		$(SRCDIR)/server/sockets.cpp

OBJECTS = $(patsubst $(SRCDIR)/%.cpp, $(OBJDIR)/%.o, $(SRCS))
DEPS = $(OBJECTS:.o=.d)

all: $(NAME)

$(NAME): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $(NAME) $(OBJECTS)

# -MMD -MP generates .d files so header edits trigger a recompile
$(OBJDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

-include $(DEPS)

clean:
	rm -rf $(OBJDIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
