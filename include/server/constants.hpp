#pragma once

#define CLIENT_TIMEOUT 5
#define DRAIN_TIMEOUT 2         // seconds to keep reading after the response before closing
#define CGI_TIMEOUT 60          // seconds without pipe activity
#define CGI_MAX_RUNTIME 120     // total seconds per CGI process
#define EPOLL_TIMEOUT 1000
#define MAX_EVENTS 64
#define MAX_INTERNAL_REDIRECTS 10
