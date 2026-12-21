_This project has been created as part of the 42 curriculum by mschippe, ebarbash._

# webserv

## Description

webserv is a non-blocking HTTP 1.0 server written in C++, a simplified version of NGINX web server. We deal with multiple clients supporting I/O multiplexing, which is monitoring multiple input/output channels simultaneously. 
It parses a configuration file, creates one or more server instances, and serves static content from the `examples/default/www/` directory. The project includes request parsing, routing, CGI support, redirection handling, custom error pages, uploads

The Pipeline:

Step 1: Parse config - create instance of an epoll - set up listeners - run server
Step 2: Inside run we have our event loop - create an array of events, pass it to the kernel, with epoll_wait() we check for events (be it a client trying to connect, a client sending a request, a CGI running, or a client ready to receive a message)
Inside step 2: 

- (see event_loop): accepting client is easy, we add its socket fd to our events struct
- request received, EPOLLIN is triggered, we start receiving the request from the client! we keep reading it and appending it to the parsed request till we reach the end of it, so we can move on to actually handling it. Each read from the client request is a separate event (one event - one recv/send). The whole lifecycle is: you're watched for reading → a series of EPOLLIN events, one recv each, until the request is done (or broken, or timed out) → epollMod switches you to writing, or to nothing during CGI → a series of EPOLLOUT events, one send each, until everything is sent → DONE → closed. 
- in case of CGI: we do routing in onReadable, then at the stage of handling the client event we start cgi watch. at that stage the server knows about the CGI running the script and we deal with it in the event loop

Step 3: constructing the response and sending it back to the client! be it a valid response or an error which we deal with as well :3

The whole time the server watches for timeouts as well and closes clients that are unresponsive/closes finished connections.


## Instructions

### Compilation

Build the project from the repository root with:

```bash
make
```

This produces the `webserv` executable.

Feel free to provide your own config file/change ours when running webserv.

### Execution

Run the server from the repository root with the default configuration (`examples/default/config.conf`):

```bash
./webserv
```

Or provide a custom configuration file:

```bash
./webserv examples/two-sites/config.conf
```

The default configuration serves `examples/default/www/` on ports `8080` and `8081`. The two-site example serves Daybreak on port `8082` and Nightfall on port `8083`.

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
4. What is NGINX: https://www.youtube.com/watch?v=9J1nJOivdyw
5. I/O multiplexing: https://www.youtube.com/watch?v=2CjQbMGYNIk&t=454s


## Ai use

Mostly explaining new confusing concepts on networks programming/sockets, how to work with I/O multiplexing, how polling works etc
Editing .gitignore (cause faster)
Explaining new C++ syntax since we're both a bit behind on our modules
Help with testing