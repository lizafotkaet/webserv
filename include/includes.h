#pragma once

#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include <unistd.h>
#include <netdb.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <iostream>
#include <string_view>
#include <unordered_map>
#include <map>
#include <vector>
#include <array>
#include <cstring>
#include <csignal>


#include "http/HttpParser.hpp"
#include "http/HttpRequest.hpp"
#include "http/HttpMethod.hpp"
#include "http/HttpParserResultState.hpp"
#include "http/HttpParserState.hpp"
#include "http/Router.h"
#include "config/ListenAddress.hpp"
#include "config/LocationConfig.hpp"
#include "config/ServerConfig.hpp"
#include "config/WebservConfig.hpp"
#include "server/Client.h"
#include "server/Server.h"
#include "server/constants.h"

