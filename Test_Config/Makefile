NAME = test_config

SRC = main.cpp \
      ../src/config_parser/ConfigParser.cpp \
      ../src/config_parser/ConfigDebug.cpp

OBJS = ${SRC:.cpp=.o}
DEPS = ${OBJS:.o=.d}

INCLUDE = -I../inc

CC = c++
CPPFLAGS = -Wall -Wextra -Werror -pedantic -std=c++98 -g

.cpp.o:
	${CC} ${CPPFLAGS} ${INCLUDE} -MMD -MP -c $< -o ${<:.cpp=.o}

all: ${NAME}

${NAME}: ${OBJS}
	${CC} ${CPPFLAGS} ${INCLUDE} ${OBJS} -o ${NAME}

run: ${NAME}
	./${NAME}

clean:
	rm -f ${OBJS} ${DEPS}

fclean: clean
	rm -f ${NAME}

re: fclean all

-include ${DEPS}

.PHONY: all run clean fclean re
