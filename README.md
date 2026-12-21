_This project has been created as part of the 42 curriculum by mschippe, ebarbash._

# webserv

## Description

webserv is a lightweight HTTP server written in C++. It parses a configuration file, creates one or more server instances, and serves static content from the `www/` directory. The project includes request parsing, routing, CGI support, redirection handling, custom error pages, uploads

The Pipeline:

Step 1: Parse config - create instance of an epoll - set up listeners - run server
Step 2: Inside run we have our event loop - create an array of events, pass it to the kernel, with epoll_wait() we check for events (be it a client trying to connect, a client sending a request, a CGI running, or a client ready to receive a message)
Inside step 2: 

- (see event_loop): accepting client is easy, we add its socket fd to our events struct
- request received, EPOLLIN is triggered, we start receiving the request from the client! we keep reading it and appending it to the parsed request till we reach the end of it, so we can move on to actually handling it. Each read from the client request is a separate event (one event - one recv/send). The whole lifecycle is: you're watched for reading → a series of EPOLLIN events, one recv each, until the request is done (or broken, or timed out) → epollMod switches you to writing, or to nothing during CGI → a series of EPOLLOUT events, one send each, until everything is sent → DONE → closed. 


## Instructions

### Compilation

Build the project from the repository root with:

```bash
make
```

This produces the `webserv` executable.

Feel free to provide your own config file/change ours when running webserv.

### Execution

Run the server with the default configuration:

```bash
./webserv
```

Or provide a custom configuration file:

```bash
./webserv config/config.conf
```

The default configuration listens on port `8080` and serves files from `www/`.

### Cleanup

Remove build artifacts with:

```bash
make clean
```

Remove the executable and build artifacts with:

```bash
make fclean
```

Rebuild everything from scratch with:

```bash
make re
```

## Resources

1. Our amazing peers! Special thanks to kvalerii for sharing her notion page with all the necessary resources on HTTP/CGI RFC standards, videos on I/O multiplexing and stuff like that (access by invitation only unfortunately :C): https://app.notion.com/p/Webserv-2ccbb6719266809abe81e89107167d86
2. Beej's guide to networking: https://beej.us/guide/bgnet/
3. This (the best imo (ebarbash)) tutorial on C++: https://www.learncpp.com/


## Ai use

