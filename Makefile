NAME = webserv
HTTP_TEST = webserv-http-test

PARSER_SRC = src/HttpRequestsParser/ParseRequestLine.cpp \
	  src/HttpRequestsParser/ParseHost.cpp \
	  src/HttpRequestsParser/ParseContentLength.cpp \
	  src/HttpRequestsParser/ParseTransferEncoding.cpp \
	  src/HttpRequestsParser/ParseHeader.cpp \
	  src/HttpRequestsParser/ParseBody.cpp \
	  src/HttpRequestsParser/Parser.cpp \
	  src/HttpRequestsParser/ParseUtils.cpp \
	  src/HttpRequestsParser/Exceptions.cpp \
	  src/utils/HttpHeaderParser.cpp \
	  src/utils/StringUtils.cpp \
	  src/utils/UrlDecode.cpp

SERVER_SRC = src/server/main.cpp src/server/ListenSocket.cpp src/server/EventLoop.cpp \
             src/server/Client.cpp src/config_parser/ConfigParser.cpp \
             src/response/HttpResponse.cpp src/response/ResponseHelpers.cpp src/cgi/CgiResponseParser.cpp \
             src/cgi/Cgi.cpp src/cgi/ProcessConnect.cpp src/cgi/ProcessPipe.cpp \
             src/response/RequestHandler.cpp src/response/PathUtils.cpp src/response/StaticFile.cpp \
             src/methods/Get.cpp src/methods/Post.cpp src/methods/Delete.cpp ${PARSER_SRC}
SERVER_OBJS = ${SERVER_SRC:.cpp=.o}

HTTP_TEST_SRC = ${PARSER_SRC} tests/http/HttpRequestsTest.cpp tests/http/TestScript.cpp
HTTP_TEST_OBJS = ${HTTP_TEST_SRC:.cpp=.o}

ALL_OBJS = $(sort ${SERVER_OBJS} ${HTTP_TEST_OBJS})
DEPS = ${ALL_OBJS:.o=.d}

INCLUDE = -I inc

CC = c++
RM = rm -f
CPPFLAGS = -Wall -Wextra -Werror -pedantic -std=c++98 -g

.cpp.o:
		${CC} ${CPPFLAGS} ${INCLUDE} -MMD -MP -c $< -o ${<:.cpp=.o}

$(NAME): ${SERVER_OBJS}
		${CC} ${CPPFLAGS} ${SERVER_OBJS} -o ${NAME}

all:	${NAME}

$(HTTP_TEST): ${HTTP_TEST_OBJS}
		${CC} ${CPPFLAGS} ${INCLUDE} ${HTTP_TEST_OBJS} -o ${HTTP_TEST}

test-http: ${HTTP_TEST}
		./${HTTP_TEST}

test-config:
		${MAKE} -C tests/config run

test: test-http test-config

-include ${DEPS}

clean:
		${RM} ${ALL_OBJS} ${DEPS}

fclean:	clean
		${RM} ${NAME} ${HTTP_TEST}

re: fclean all

.PHONY: all test-http test-config test clean fclean re
